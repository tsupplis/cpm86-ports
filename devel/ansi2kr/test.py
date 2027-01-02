"""Source-preservation regressions for host and CP/M-86 ANSI2KR."""
from pathlib import Path
import os
import resource
import signal
import subprocess
import tempfile

root=Path(__file__).resolve().parent
source=b'int main(void)\n{\n  return 7;\n}\n'
checks=0

for target in ('host','cpm86'):
    command=[str(root/'ansi2kr')] if target=='host' else ['emu2',str(root/'ansi2kr.cmd')]
    aliases=[('SRC.C','SRC.C')]
    if target=='host':
        aliases += [('SRC.C','./SRC.C'),('SRC.C','HARD.C'),('SRC.C','LINK.C')]
    else:
        aliases += [('SRC.C','src.c'),('A:SRC.C','a:src.c'),('PLAIN','PLAIN.')]
    for infile,outfile in aliases:
        with tempfile.TemporaryDirectory() as folder:
            wd=Path(folder)
            name='PLAIN' if infile=='PLAIN' else 'SRC.C'
            original=wd/name
            original.write_bytes(source)
            if outfile=='HARD.C': os.link(original,wd/outfile)
            if outfile=='LINK.C': (wd/outfile).symlink_to(original.name)
            p=subprocess.run(command+[infile,outfile],cwd=wd,
                             stdin=subprocess.DEVNULL,capture_output=True,timeout=5)
            text=(p.stdout+p.stderr).decode('latin1')
            assert 'same file' in text,(target,infile,outfile,text)
            assert original.read_bytes()==source,(target,infile,outfile,text)
            checks+=1

    with tempfile.TemporaryDirectory() as folder:
        wd=Path(folder)
        (wd/'SRC.C').write_bytes(source)
        p=subprocess.run(command+['SRC.C','OUT.C'],cwd=wd,
                         stdin=subprocess.DEVNULL,capture_output=True,timeout=5)
        text=(p.stdout+p.stderr).decode('latin1')
        assert p.returncode==0,text
        assert (wd/'SRC.C').read_bytes()==source,text
        output=next(p for p in wd.iterdir() if p.name.upper()=='OUT.C').read_bytes()
        assert b'main()' in output and b'return 7;' in output,(target,output,text)
        checks+=1

LONG_NAMES=['argument_number_%d'%n for n in range(8)]
LONG_LIST=','.join('unsigned char '+name for name in LONG_NAMES)
# Input text, options and the exact converted text.
conversions=(
    ('array parameters','int main(int argc,char *argv[])\n','-e',
     'int main(argc,argv)int argc;char *argv[];\n'),
    ('sized array parameter','int sum(int a[10],int n)\n','-e',
     'int sum(a,n)int a[10];int n;\n'),
    ('quoted text','  const char *s=" const short (int) ";char c=\'"\';const int d;\n','-e',
     '   char *s=" const short (int) ";char c=\'"\'; int d;\n'),
    ('escaped quotes','  puts("a \\" const b");const int d;\n','-e',
     '  puts("a \\" const b"); int d;\n'),
    ('comment with an apostrophe',"  /* don't const */ const char c='a';\n",'-e',
     "  /* don't const */  char c='a';\n"),
    ('unfinished quote',"  it's const int\n",'-e',"  it's  int\n"),
    ('cast before a string','  p=(char *)"(int)";\n','-e','  p="(int)";\n'),
    ('cast kept with -u','  p=(char *)"(int)";\n','-eu','  p=(char *)"(int)";\n'),
    ('long parameter list','int f('+LONG_LIST+')\n','-e',
     'int f('+','.join(LONG_NAMES)+')'+LONG_LIST.replace('unsigned char','char').replace(',',';')+';\n'),
    ('long C++ comment','// '+'word '*40+'\nint x;\n','-e','\nint x;\n'),
    ('sizeof a type','  n=sizeof(int)+sizeof (char *);\\n','-e','  n=sizeof(int)+sizeof (char *);\\n'),
    ('unnamed parameter','int f(int);\\n','-e','int f(int);\\n'),
    ('casts','  if(x)return (char)x;\\n  y=(int)z+f((char)c);\\n','-e','  if(x)return x;\\n  y=z+f(c);\\n'),
    ('signed array','signed x[sizeof(int *)];\n','-e','signed x[sizeof(int *)];\n'),
    ('100-letter name','int '+'n'*100+'(void)\n','-e','int '+'n'*100+'()\n'),
)
for target in ('host','cpm86'):
    command=[str(root/'ansi2kr')] if target=='host' else ['emu2',str(root/'ansi2kr.cmd')]
    for name,text,option,expected in conversions:
        with tempfile.TemporaryDirectory() as folder:
            wd=Path(folder)
            (wd/'SRC.C').write_bytes(text.encode())
            p=subprocess.run(command+[option,'SRC.C','OUT.C'],cwd=wd,
                             stdin=subprocess.DEVNULL,capture_output=True,timeout=5)
            output=next(p for p in wd.iterdir() if p.name.upper()=='OUT.C').read_bytes()
            output=output.replace(b'\r',b'').rstrip(b'\x1a\0').decode()
            assert p.returncode==0 and output==expected,(target,name,output)
            checks+=1
    with tempfile.TemporaryDirectory() as folder:
        p=subprocess.run(command+['-m'],cwd=folder,stdin=subprocess.DEVNULL,
                         capture_output=True,timeout=5)
        text=(p.stdout+p.stderr).decode('latin1')
        assert 'usage:' in text and 'ver [' not in text,(target,'options without a file',text)
        checks+=1


def small_files():
    """Make every write past 512 bytes fail, like a full disk."""
    signal.signal(signal.SIGXFSZ,signal.SIG_IGN)
    resource.setrlimit(resource.RLIMIT_FSIZE,(512,512))


with tempfile.TemporaryDirectory() as folder:
    (Path(folder)/'SRC.C').write_bytes(b'int x;\n'*1000)
    p=subprocess.run([str(root/'ansi2kr'),'SRC.C','OUT.C'],cwd=folder,preexec_fn=small_files,
                     stdin=subprocess.DEVNULL,capture_output=True,timeout=5)
    assert p.returncode!=0 and b"can't write" in p.stderr,p.stderr
    checks+=1
print('ANSI2KR: %d same-file preservation and conversion checks passed'%checks)

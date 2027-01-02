"""Small acceptance suite for the XLISP 1.1 port."""
from pathlib import Path
import fcntl
import os
import pty
import subprocess
import tempfile
import termios
import time
import tty

root=Path(__file__).resolve().parent
checks=[
 ('arithmetic','(== (+ 7 (* 3 4)) 19)'),
 ('negative','(== (- 0 9) -9)'),
 ('division','(== (/ 21 3) 7)'),
 ('lists',"(equal (cons 1 '(2 3)) '(1 2 3))"),
 ('reverse',"(equal (reverse '(1 2 3)) '(3 2 1))"),
 ('append',"(equal (append '(1 2) '(3 4)) '(1 2 3 4))"),
 ('strings','(== (strlen (strcat "CP" "/M")) 4)'),
 ('length','(== (strlen "hello") 5)'),
 ('recursion','(== (fact 6) 720)'),
 ('arguments','(== (bump 10) 11)'),
 ('binding-restored','(== outer 99)'),
 ('loop','(== total 10)'),
 ('gc-retains-values',"(equal kept '(17 23 42))"),
 ('file-read','(== first-byte 65)'),
 ('missing-file','(null (fopen "ABSENT.TXT" "r"))'),
]
preamble='''(defun fact (n) (cond ((<= n 1) 1) (t (* n (fact (- n 1))))))
(setq outer 99)
(defun bump (outer) (+ outer 1))
(setq total 0)
(repeat 5 (setq total (+ total 2)))
(setq kept (list 17 23 42))
(repeat 300 (list 1 2 3 4))
(gc)
(princ "STRING:" (strcat "CP" "/M") "\\n")
(setq f (fopen "DATA.BIN" "w"))
(putc 65 f)
(putc 0 f)
(putc 255 f)
(fclose f)
(setq f (fopen "DATA.BIN" "r"))
(setq first-byte (getc f))
(fclose f)
'''
script=preamble+''.join('(cond (%s (print "PASS:%s")) (t (print "FAIL:%s")))\n'%(condition,name,name) for name,condition in checks)+'(exit 0)\n'
for eol in ('\n','\r\n'):
    with tempfile.TemporaryDirectory() as folder:
        wd=Path(folder);(wd/'CHECK.LSP').write_bytes(script.replace('\n',eol).encode())
        p=subprocess.run(['emu2',str(root/'xlisp.cmd'),'CHECK.LSP'],cwd=wd,
                         stdin=subprocess.DEVNULL,capture_output=True,start_new_session='CPM86_TEST_CONSOLE' not in os.environ,timeout=10)
        text=(p.stdout+p.stderr).decode('latin1')
        assert 'STRING:CP/M' in text,text
        assert 'error:' not in text.lower() and 'FAIL:' not in text,text
        for name,_ in checks: assert text.count('PASS:'+name+'"')==1,(name,text)
        data=next(wd.glob('*.[bB][iI][nN]')).read_bytes()
        assert data[:3]==b'A\0\xff' and set(data[3:])<= {0x1a},data
        print('XLISP: %d checks passed (%s input)'%(len(checks)+1,'CRLF' if eol=='\r\n' else 'LF'))

with tempfile.TemporaryDirectory() as folder:
    wd=Path(folder)
    lines=[b'\n',b'A'*98+b'\n',b'B'*99+b'\n',b'C'*160+b'\n',
           b'D'*4096+b'\n',b'tail']
    payload=b''.join(lines)
    (wd/'LINES.TXT').write_bytes(payload)
    script='(setq f (fopen "LINES.TXT" "r"))\n(setq g (fopen "COPY.TXT" "w"))\n'
    for i,line in enumerate(lines):
        script+=('(setq s (fgets f))\n(gc)\n'
                 '(cond ((== (strlen s) %d) (print "LINE:%d")) '
                 '(t (print "FAIL:line")))\n(fputs s g)\n')%(len(line),i)
    script+='(cond ((null (fgets f)) (print "EOF-OK")) (t (print "FAIL:eof")))\n'
    script+='(fclose f)\n(fclose g)\n(exit 0)\n'
    (wd/'CHECK.LSP').write_text(script)
    p=subprocess.run(['emu2',str(root/'xlisp.cmd'),'CHECK.LSP'],cwd=wd,
                     stdin=subprocess.DEVNULL,capture_output=True,timeout=10)
    text=(p.stdout+p.stderr).decode('latin1')
    assert 'FAIL:' not in text and 'error:' not in text.lower(),text
    for i in range(len(lines)): assert 'LINE:%d'%i in text,text
    assert 'EOF-OK' in text,text
    data=next(p for p in wd.iterdir() if p.name.upper()=='COPY.TXT').read_bytes()
    expected=payload.replace(b'\n',b'\r\n')
    assert data[:len(expected)]==expected,(len(data),text)
    assert set(data[len(expected):]) <= {0x1a},data[len(expected):]
    print('XLISP: long-line contents, boundaries, EOF and GC retention passed')

for length,dot,reject in ((95,False,False),(96,False,True),
                          (99,True,False),(100,True,True),(160,False,True)):
    with tempfile.TemporaryDirectory() as folder:
        wd=Path(folder)
        name='A'*length
        if dot: name=name[:-1]+'.'
        pieces=' '.join('"'+name[i:i+80]+'"' for i in range(0,len(name),80))
        script='(load (strcat %s))\n(princ "NAME-CHECK-END\\n")\n(exit 0)\n'%pieces
        (wd/'CHECK.LSP').write_text(script)
        args=['CHECK.LSP'] if reject else [name]
        p=subprocess.run(['emu2',str(root/'xlisp.cmd')]+args,cwd=wd,
                         input=b'(exit 0)\r\n',capture_output=True,timeout=5)
        text=(p.stdout+p.stderr).decode('latin1')
        assert ('file name too long' in text)==reject,(length,dot,text)
        if reject:
            assert 'NAME-CHECK-END' in text,(length,dot,text)
        else:
            assert 'for input' in text,(length,dot,text)
print('XLISP: 5 filename and default-extension boundary checks passed')

# Run the real sweep/free functions with counted vector releases. The parent
# can occupy either side of its child after free-list reuse.
memory=(root/'xldmem.c').read_text()
keymaps=(root/'xlkmap.c').read_text()
sweep=memory[memory.index('static sweep()'):memory.index('/* addseg -')]
release=keymaps[keymaps.index('xlkmfree(km)'):keymaps.index('/* xlkinit -')]
mark=keymaps[keymaps.index('xlkmmark(km)'):keymaps.index('/* xlkmfree -')]
harness=r'''
#include <stdio.h>
#include "xlisp.h"
#define KMSIZE 256
struct segment {
    int sg_size;
    struct segment *sg_next;
    struct node sg_nodes[2];
};
static struct segment storage,*segs = &storage;
static struct node *fnodes;
static int nfree,root_frees,child_frees,bad_frees;
static struct node *rootmap[256],*childmap[256];
int counted_free(p)
  char *p;
{
    if (p == (char *)rootmap) ++root_frees;
    else if (p == (char *)childmap) ++child_frees;
    else ++bad_frees;
}
strfree(p)
  char *p;
{
    ++bad_frees;
}
#define free counted_free
'''+mark+release+sweep+r'''
main()
{
    struct node *parent,*child;
    int order;
    storage.sg_size = 2;
    for (order = 0; order < 2; ++order) {
        parent = &storage.sg_nodes[order];
        child = &storage.sg_nodes[1-order];
        parent->n_type = child->n_type = KMAP;
        parent->n_flags = child->n_flags = 0;
        parent->n_kmap = (struct node *(*)[])rootmap;
        child->n_kmap = (struct node *(*)[])childmap;
        rootmap[65] = child;
        root_frees = child_frees = bad_frees = 0;
        xlkmmark(parent);
        sweep();
        if (root_frees || child_frees || bad_frees ||
            parent->n_type != KMAP || child->n_type != KMAP || nfree != 0) {
            printf("FAIL: live nested keymap collected\n");
            exit(1);
        }
        sweep();
        if (root_frees != 1 || child_frees != 1 || bad_frees ||
            parent->n_type != FREE || child->n_type != FREE || nfree != 2) {
            printf("FAIL: keymap sweep order %d (%d/%d/%d)\n",
                   order,root_frees,child_frees,bad_frees);
            exit(1);
        }
    }
    printf("PASS: keymap vectors freed once in both sweep orders\n");
    exit(0);
}
'''
with tempfile.TemporaryDirectory() as folder:
    wd=Path(folder)
    (wd/'SWEEP.C').write_text(harness)
    (wd/'xlisp.h').write_bytes((root/'xlisp.h').read_bytes())
    command = ['aztec43_acc', '-I.', '-target=cpm86', '-squeeze', '-o', 'SWEEP.CMD', 'SWEEP.C']
    p=subprocess.run(command,cwd=wd,capture_output=True,timeout=30)
    assert p.returncode==0,(command,p.stdout,p.stderr)
    p=subprocess.run(['emu2',str(wd/'SWEEP.CMD')],cwd=wd,
                     stdin=subprocess.DEVNULL,capture_output=True,timeout=5)
    text=(p.stdout+p.stderr).decode('latin1')
    assert 'PASS: keymap vectors' in text,text
    print(text.strip())

for value in ('nil','17'):
    for method in ('key "a" \'go','process nil'):
        with tempfile.TemporaryDirectory() as folder:
            wd=Path(folder)
            script=(
                "(Keymap 'answer 'invalidate '(value) '((setq keymap value)))\n"
                "(setq km (Keymap 'new))\n"
                "(km 'invalidate %s)\n(km '%s)\n"%(value,method))
            (wd/'CHECK.LSP').write_text(script)
            p=subprocess.run(['emu2',str(root/'xlisp.cmd'),'CHECK.LSP'],cwd=wd,
                             input=b'(princ "GUARD-RECOVERED\\n")\n(exit 0)\n',
                             capture_output=True,timeout=5)
            text=(p.stdout+p.stderr).decode('latin1')
            assert 'error: bad keymap object' in text,(value,method,text)
            assert 'GUARD-RECOVERED' in text,(value,method,text)
print('XLISP: NULL/wrong-type keymaps rejected by key and process')

with tempfile.TemporaryDirectory() as folder:
    wd=Path(folder)
    script=r'''
(setq live (Keymap 'new))
(live 'key "ab" 'go)
(repeat 100
    (setq garbage (Keymap 'new))
    (garbage 'key "xyz" 'go)
    (gc)
    (setq garbage nil)
    (gc))
(live 'key "ab" 'go)
(live 'key "ac" 'go)
(gc)
(princ "KEYMAP-GC-OK\n")
(exit 0)
'''
    (wd/'CHECK.LSP').write_text(script)
    p=subprocess.run(['emu2',str(root/'xlisp.cmd'),'CHECK.LSP'],cwd=wd,
                     stdin=subprocess.DEVNULL,capture_output=True,timeout=10)
    text=(p.stdout+p.stderr).decode('latin1')
    assert 'error:' not in text.lower(),text
    assert 'KEYMAP-GC-OK' in text,text
    print('XLISP: keymap GC stress and live nested-key updates passed')

def session(script,files=(),cmd=()):
    """Type a script at the prompt and return everything printed."""
    with tempfile.TemporaryDirectory() as folder:
        wd=Path(folder)
        for name,content in files: (wd/name).write_bytes(content)
        p=subprocess.run(['emu2',str(root/'xlisp.cmd'),*cmd],cwd=wd,
                         input=(script+'\n(princ "STILL-ALIVE\\n")\n(exit 0)\n').encode(),
                         capture_output=True,timeout=10)
        text=(p.stdout+p.stderr).decode('latin1')
        assert 'STILL-ALIVE' in text,(script,text[-400:])
        return text

# The expected integers follow from 16-bit two's complement arithmetic.
for expression,value in (
    ('(< -20000 20000)','t'),('(> 20000 -20000)','t'),('(<= 20000 -20000)','()'),
    ('(>= -20000 20000)','()'),('(== -32767 32767)','()'),('(< 3 3)','()'),
    ('(/ (- -32767 1) -1)','-32768'),('(% (- -32767 1) -1)','0'),
    ('(/ 7 -1)','-7'),('(/ -7 2)','-3'),('(% 7 3)','1'),
    ('(substr "abcdef" 2 3)','"bcd"'),('(substr "abcdef" 5 30)','"ef"'),
    ('(substr "abcdef" 3)','"cdef"'),('(substr "abcdef" 7)','""'),
    ('(substr "abcdef" 2 32767)','"bcdef"'),('(substr "abcdef" 2 0)','""'),
    ('(read "foo")','foo'),('(read "42")','42'),('(read "(a b)")','(a b)'),
    ("(equal nil '(1))",'()'),("(equal '(1) nil)",'()'),
    ("(equal '(1 (2)) '(1 (2)))",'t'),
):
    # A bare expression echoes its value on the line after the prompt.
    text=session(expression)
    assert text.split('> \n')[1].split('\r\n')[0]==value,(expression,value,text)
for expression,message in (
    ('(/ 5 0)','division by zero'),('(% 5 0)','division by zero'),
    ('(substr "abcdef" 0 3)','bad substring range'),
    ('(substr "abcdef" -4)','bad substring range'),
    ('(substr "abcdef" 2 -1)','bad substring range'),
    ('(read "")','unexpected end of string'),('(read "(a b")','unexpected end of string'),
):
    text=session(expression)
    assert 'error: '+message in text,(expression,text)
print('XLISP: 30 integer, substring, string-reader and comparison checks passed')

deep='(defun down (n) (cond ((== n 0) 0) (t (+ 1 (down (- n 1))))))\n'
for prepare in ('','(expand 200)\n'):
    levels=20 if prepare else 200
    text=session(deep+prepare+'(princ "DEPTH:" (down %d) "\\n")'%levels)
    assert 'DEPTH:%d'%levels in text,(prepare,text[-400:])
    text=session(deep+prepare+'(down 20000)\n(princ "DEPTH:" (down 15) "\\n")')
    assert 'error: evaluation too deep' in text and 'DEPTH:15' in text,(prepare,text[-400:])
lists="(setq a nil)\n(setq b nil)\n(repeat 1500 (setq a (cons 1 a)) (setq b (cons 1 b)))\n"
assert '> \nt\r\n' in session(lists+'(equal a b)')
assert 'error: evaluation too deep' in session(lists+'(expand 200)\n(equal a b)')
text=session('(load "nest")',[('nest.lsp',b'('*3000+b'\n')])
# Each level also takes a node, so the heap can reach the reserve first.
assert 'error: evaluation too deep' in text or 'error: insufficient node space' in text,text[-400:]
print('XLISP: runaway recursion is an error with an empty and a full heap')

text=session('(load "one")\n'*40+'(princ "LOADED:" count "\\n")',
             [('one.lsp',b'(setq count (cond (count (+ count 1)) (t 1)))\n')])
assert 'LOADED:40' in text and "can't open" not in text,text[-400:]
text=session('(load "bad")\n'*40+'(load "one")\n(princ "LOADED:" count "\\n")',
             [('bad.lsp',b'(null-function)\n(setq count 9)\n'),('one.lsp',b'(setq count 1)\n')])
assert 'LOADED:1' in text and "can't open" not in text,text[-400:]
text=session('(load "pad")\n(princ "LOADED:" value "\\n")',
             [('pad.lsp',b'(setq value 5)\r\n'+b'\x1a'*60)])
assert 'LOADED:5' in text and 'error' not in text,text[-400:]
print('XLISP: repeated, failing and Ctrl-Z padded loads passed')

# A pause between the keys of a sequence must not restart it.
with tempfile.TemporaryDirectory() as folder:
    wd=Path(folder)
    (wd/'CHECK.LSP').write_text(
        "(setq App (Class 'new))\n(App 'answer 'go '(key) '((princ \"GOT:\" key \"\\n\") nil))\n"
        "(setq app (App 'new))\n(setq km (Keymap 'new))\n(km 'key \"ab\" 'go)\n"
        "(princ \"READY\\n\")\n(km 'process (list app))\n(exit 0)\n")
    master,slave=pty.openpty()
    tty.setraw(slave)
    attrs=termios.tcgetattr(slave)
    attrs[6][termios.VMIN]=0
    termios.tcsetattr(slave,termios.TCSANOW,attrs)
    def attach_console():
        os.setsid()
        fcntl.ioctl(0,termios.TIOCSCTTY,0)
    p=subprocess.Popen(['emu2',str(root/'xlisp.cmd'),'CHECK.LSP'],cwd=wd,stdin=slave,
                       stdout=subprocess.PIPE,stderr=subprocess.STDOUT,preexec_fn=attach_console)
    try:
        for byte in b'ab':
            time.sleep(0.4)
            os.write(master,bytes([byte]))
        text=p.communicate(timeout=3)[0].decode('latin1')
    finally:
        if p.poll() is None:
            p.kill()
            p.wait()
        os.close(master)
        os.close(slave)
    assert 'GOT:ab' in text,text
    print('XLISP: slowly typed key sequence passed')

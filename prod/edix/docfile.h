/* Opening and saving the active document. */
#ifndef DOCFILE_H
#define DOCFILE_H

/* Check the spelling only. Open and Save As also apply this check. */
int validName(const char *name);

#define SAVE_OTHER_NAME (-1)
/* Replace the document only after a complete load. An empty name opens an
 * untitled buffer. allow_new also accepts a missing file. Failure returns
 * zero and leaves the current document and undo history intact. Opening
 * always cancels a pending overwrite, including on failure. */
int editorOpen(const char *name, int allow_new);
/* Why the last failed editorOpen refused the file, as one sentence. */
const char *editorOpenError(void);
/* Save As always writes, even for an unchanged buffer. Both saves return
 * 1 on success, 0 on failure or SAVE_OTHER_NAME to request another path.
 * Only success updates the name and clears the dirty flag. */
int editorSave(void);
int editorSaveAs(const char *name);
/* If the name belongs to another file, repeat the save to replace it. The
 * command loop cancels this permission on any other key. */
int overwritePending(void);
void cancelOverwrite(void);
#endif

/* Ctrl-B latches the anchor and accepting a Find selects the hit.
 * ROW_TABLE_LIMIT bounds one contiguous row-table allocation in bytes. */
#ifndef PROFILE_H
#define PROFILE_H
#define EDITOR_NAME "EDIX"
#define HELP_HINT "F1 Help  Ctrl-S Save  Ctrl-F Find  Ctrl-Q Quit"
#define SELECT_HINT "Select text with Ctrl-B and a movement key."
#define LATCH_SELECTION 1
#define ROW_TABLE_LIMIT 32767UL
#define SEARCH_DEFAULT_FOLDED 1
#define SEARCH_SELECTS_MATCH 1
#define FIND_EXACT_LABEL "Find (exact case): "
#define REPLACE_EXACT_LABEL "Replace all (exact case): "
int editorReadSearchKey(void);
#endif

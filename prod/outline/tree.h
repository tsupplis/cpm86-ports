#ifndef TREE_H
#define TREE_H

/* Three bounded copies (live, undo and a pending load) fit in one Aztec
 * DATA segment with room for stdio and the stack. Never pass a tree by value. */
#define MAX_ITEMS 200
#define MAX_DEPTH 9
#define TEXT_LEN 70

enum { HEADING = 'H', FOLDED = 'C', NOTE = 'N' };

typedef struct {
    unsigned char depth, kind;
    char text[TEXT_LEN + 1];
} Item;

/* Preorder, with zero-based depths. Only headings can have children.
 * The selected item is always visible. Empty documents use current = 0. */
typedef struct {
    int count, current, dirty;
    Item items[MAX_ITEMS];
} Tree;

/* A subtree occupies [index, branch_end). Navigation returns -1 for a
 * missing relative. Visible traversal alone skips folded descendants
 * and must start from a visible item. */
int branch_end(const Tree *tree, int index);
int parent_of(const Tree *tree, int index);
int sibling(const Tree *tree, int index, int direction);
int visible_step(const Tree *tree, int index, int direction);
void select_item(Tree *tree, int index);
void move_cursor(Tree *tree, int distance);
void toggle_branch(Tree *tree);
void fold_all(Tree *tree, int fold);
int find_next(Tree *tree, const char *query);

/* Validate a new record against its predecessor before appending.
 * Used to construct a temporary tree from disk. */
int append_item(Tree *tree, int depth, int kind, const char *text);
int valid_text(const char *text);

#endif

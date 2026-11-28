#ifndef ARKEN_LINKED_LIST_H
#define ARKEN_LINKED_LIST_H

#include <stdbool.h>
#include <stddef.h>

typedef struct DelimiterNode {
    char delimiter;
    size_t line;
    size_t column;
    struct DelimiterNode *next;
} DelimiterNode;

/* Initialize the head to NULL before use. The list owns its nodes. */
/* Returns false on allocation failure or a NULL head argument. */
bool linked_list_push(DelimiterNode **head, char delimiter,
                      size_t line, size_t column);

/* Removes and frees the first node; false if empty or invalid. */
bool linked_list_pop(DelimiterNode **head);

/* Borrowed pointer, valid until the node is removed or cleared. */
const DelimiterNode *linked_list_peek(const DelimiterNode *head);

bool linked_list_is_empty(const DelimiterNode *head);

/* Frees all nodes and resets the head to NULL. */
void linked_list_clear(DelimiterNode **head);

#endif

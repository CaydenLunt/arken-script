#include "linked_list.h"
#include <stdlib.h>

bool linked_list_push(DelimiterNode **head, char delimiter,
                      size_t line, size_t column)
{
    if (head == NULL) {
        return false;
    }

    DelimiterNode *node = malloc(sizeof *node);
    if (node == NULL) {
        return false;
    }

    node->delimiter = delimiter;
    node->line = line;
    node->column = column;
    node->next = *head;
    *head = node;

    return true;
}

bool linked_list_pop(DelimiterNode **head)
{
    if (head == NULL || *head == NULL) {
        return false;
    }

    DelimiterNode *node = *head;
    *head = node->next;
    free(node);

    return true;
}

const DelimiterNode *linked_list_peek(const DelimiterNode *head)
{
    return head;
}

bool linked_list_is_empty(const DelimiterNode *head)
{
    return head == NULL;
}

void linked_list_clear(DelimiterNode **head)
{
    while (linked_list_pop(head)) {
        /* Each iteration releases one node. */
    }
}

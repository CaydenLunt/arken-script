#include "list_test_adapter.h"
#include "../../compiler/frontend/validator/linked_list.h"

#include <limits.h>
#include <stdlib.h>

struct ListTestAdapter
{
    DelimiterNode *head;
};

/* A link is either the list head or an existing node's next field.
 * Production push/pop perform all node allocation, linking, and freeing.
 */
static DelimiterNode **find_link(ListTestAdapter *list, size_t index)
{
    DelimiterNode **link = &list->head;
    while (index != 0 && *link != NULL)
    {
        link = &(*link)->next;
        --index;
    }
    return index == 0 ? link : NULL;
}

ListTestAdapter *list_test_create(void)
{
    ListTestAdapter *list = malloc(sizeof *list);
    if (list != NULL)
    {
        list->head = NULL;
    }
    return list;
}

void list_test_destroy(ListTestAdapter *list)
{
    linked_list_clear(&list->head);
    free(list);
}

size_t list_test_size(const ListTestAdapter *list)
{
    const DelimiterNode *node = list->head;
    size_t count = 0;
    while (node != NULL)
    {
        ++count;
        node = node->next;
    }
    return count;
}

int list_test_insert(ListTestAdapter *list, size_t index, int value)
{
    DelimiterNode **link = find_link(list, index);
    if (link == NULL || value < CHAR_MIN || value > CHAR_MAX)
    {
        return 0;
    }
    return linked_list_push(link, (char)value, 0, 0);
}

int list_test_get(const ListTestAdapter *list, size_t index, int *value)
{
    const DelimiterNode *node = list->head;
    while (index != 0 && node != NULL)
    {
        node = node->next;
        --index;
    }
    node = linked_list_peek(node);
    if (node == NULL)
    {
        return 0;
    }
    *value = node->delimiter;
    return 1;
}

int list_test_remove(ListTestAdapter *list, size_t index, int *value)
{
    DelimiterNode **link = find_link(list, index);
    int removed;
    if (link == NULL || *link == NULL)
    {
        return 0;
    }
    removed = (*link)->delimiter;
    if (!linked_list_pop(link))
    {
        return 0;
    }
    *value = removed;
    return 1;
}

void list_test_clear(ListTestAdapter *list)
{
    linked_list_clear(&list->head);
}

#ifndef ARKEN_LIST_TEST_ADAPTER_H
#define ARKEN_LIST_TEST_ADAPTER_H

#include <stddef.h>

/* Test-only contract, not the production linked-list API.
 * Wrappers delegate node mutations to linked_list_push/pop/clear.
 * Integer fixture values must fit in char, the production payload type.
 */
typedef struct ListTestAdapter ListTestAdapter;

/* Return an independent, empty list, or NULL on allocation failure. */
ListTestAdapter *list_test_create(void);
void list_test_destroy(ListTestAdapter *list);
size_t list_test_size(const ListTestAdapter *list);

/* Zero-based indices. Return 1 on success, 0 on failure.
 * Insert accepts [0, size]; get/remove accept [0, size).
 * Invalid indices leave contents, size, and output arguments unchanged.
 * Output pointers are always non-NULL in this suite.
 */
int list_test_insert(ListTestAdapter *list, size_t index, int value);
int list_test_get(const ListTestAdapter *list, size_t index, int *value);
int list_test_remove(ListTestAdapter *list, size_t index, int *value);

/* Remove all elements; the list remains usable. Repeated clear is valid. */
void list_test_clear(ListTestAdapter *list);

#endif

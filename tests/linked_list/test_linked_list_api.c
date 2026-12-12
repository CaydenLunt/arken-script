#include "../test_runner.h"
#include "../../compiler/frontend/validator/linked_list.h"
#include <stdio.h>
#include <stdlib.h>

#define CHECK(condition)                                                                           \
    do                                                                                             \
    {                                                                                              \
        if (!(condition))                                                                          \
        {                                                                                          \
            fprintf(stderr, "%s:%d: FAIL: %s\n", __FILE__, __LINE__, #condition);                  \
            exit(EXIT_FAILURE);                                                                    \
        }                                                                                          \
    } while (0)

static void run(size_t index, const char *name, const char *fixture)
{
    (void)index;
    (void)name;
    (void)fixture;
    /* Arrange: an empty production list, with no adapter involved. */
    DelimiterNode *head = NULL;
    const DelimiterNode *first;

    /* Act / Assert: empty and invalid arguments. */
    CHECK(linked_list_is_empty(head));
    CHECK(linked_list_peek(head) == NULL);
    CHECK(!linked_list_pop(&head));
    CHECK(head == NULL);
    CHECK(!linked_list_push(NULL, '(', 1, 2));
    CHECK(!linked_list_pop(NULL));

    /* Act / Assert: LIFO order, exact metadata, and borrowed node identity. */
    CHECK(linked_list_push(&head, '(', 0, (size_t)-1));
    first = head;
    CHECK(!linked_list_is_empty(head));
    CHECK(linked_list_peek(head) == first);
    CHECK(first->delimiter == '(');
    CHECK(first->line == 0);
    CHECK(first->column == (size_t)-1);
    CHECK(first->next == NULL);

    CHECK(linked_list_push(&head, '[', 42, 17));
    CHECK(linked_list_peek(head) == head);
    CHECK(head->delimiter == '[');
    CHECK(head->line == 42);
    CHECK(head->column == 17);
    CHECK(head->next == first);
    CHECK(linked_list_pop(&head));
    CHECK(head == first);
    CHECK(head->delimiter == '(');
    CHECK(head->line == 0);
    CHECK(head->column == (size_t)-1);

    /* Act / Assert: clear resets the actual head and permits reuse. */
    linked_list_clear(&head);
    CHECK(head == NULL);
    linked_list_clear(&head);
    CHECK(head == NULL);
    CHECK(linked_list_push(&head, '{', 3, 4));
    CHECK(linked_list_pop(&head));
    CHECK(head == NULL);
    CHECK(!linked_list_pop(&head));
}

static void enumerate(TestRunner *runner)
{
    test_case(runner, "", "linked_list.direct_api", run, 0);
}

const struct TestSuite test_suite = {enumerate, 0};

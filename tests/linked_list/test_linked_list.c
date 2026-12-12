#include "list_test_adapter.h"

#include <limits.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static const char *active_test = "linked_list";

/* Unlike assert(), checks remain enabled when NDEBUG is defined.
 * Each case runs in its own process, so a failed check exits immediately.
 */
#define CHECK(condition)                                                                           \
    do                                                                                             \
    {                                                                                              \
        if (!(condition))                                                                          \
        {                                                                                          \
            fprintf(stderr, "%s:%d: FAIL: %s: %s\n", __FILE__, __LINE__, active_test, #condition); \
            exit(EXIT_FAILURE);                                                                    \
        }                                                                                          \
    } while (0)

static ListTestAdapter *make_list(const int *values, size_t count)
{
    ListTestAdapter *list = list_test_create();
    size_t i;
    CHECK(list != NULL);
    for (i = 0; i < count; ++i)
    {
        CHECK(list_test_insert(list, i, values[i]) == 1);
    }
    return list;
}

static void expect_values(const ListTestAdapter *list, const int *expected, size_t count)
{
    size_t i;
    int value = 12345;
    CHECK(list_test_size(list) == count);
    for (i = 0; i < count; ++i)
    {
        CHECK(list_test_get(list, i, &value) == 1);
        CHECK(value == expected[i]);
    }
    value = 12345;
    CHECK(list_test_get(list, count, &value) == 0);
    CHECK(value == 12345);
}

static void empty_list(void)
{
    /* Arrange / Act */
    ListTestAdapter *list = make_list(NULL, 0);
    /* Assert */
    expect_values(list, NULL, 0);
    list_test_destroy(list);
}

static void insert_positions(void)
{
    /* Arrange */
    const int expected[] = {10, 20, 30, 40};
    ListTestAdapter *list = make_list(NULL, 0);
    /* Act */
    CHECK(list_test_insert(list, 0, 20) == 1);
    CHECK(list_test_insert(list, 0, 10) == 1);
    CHECK(list_test_insert(list, 2, 40) == 1);
    CHECK(list_test_insert(list, 2, 30) == 1);
    /* Assert */
    expect_values(list, expected, 4);
    list_test_destroy(list);
}

static void remove_positions(void)
{
    const int initial[] = {10, 20, 30, 40};
    const int after_head[] = {20, 30, 40};
    const int after_middle[] = {20, 40};
    const int after_tail[] = {20};
    size_t index;
    for (index = 0; index < 3; ++index)
    {
        /* Arrange: independent head, middle, and tail removal scenarios. */
        const int *before = index == 0 ? initial : index == 1 ? after_head : after_middle;
        const int *after = index == 0 ? after_head : index == 1 ? after_middle : after_tail;
        size_t count = 4 - index;
        int removed = 0;
        ListTestAdapter *list = make_list(before, count);
        /* Act */
        CHECK(list_test_remove(list, index == 0 ? 0 : 1, &removed) == 1);
        /* Assert */
        CHECK(removed == (index == 0 ? 10 : index == 1 ? 30 : 40));
        expect_values(list, after, count - 1);
        list_test_destroy(list);
    }
}

static void singleton_removal_and_reuse(void)
{
    /* Arrange */
    const int initial[] = {7};
    const int expected[] = {9};
    int removed = 0;
    ListTestAdapter *list = make_list(initial, 1);
    /* Act / Assert */
    CHECK(list_test_remove(list, 0, &removed) == 1);
    CHECK(removed == 7);
    expect_values(list, NULL, 0);
    CHECK(list_test_insert(list, 0, 9) == 1);
    expect_values(list, expected, 1);
    list_test_destroy(list);
}

static void duplicates_and_char_boundaries(void)
{
    /* Arrange */
    const int initial[] = {CHAR_MIN, 0, 1, 7, 7, CHAR_MAX};
    const int expected[] = {CHAR_MIN, 0, 1, 7, CHAR_MAX};
    int removed = 0;
    ListTestAdapter *list = make_list(initial, 6);
    expect_values(list, initial, 6);
    /* Act */
    CHECK(list_test_remove(list, 3, &removed) == 1);
    /* Assert */
    CHECK(removed == 7);
    expect_values(list, expected, 5);
    list_test_destroy(list);
}

static void invalid_indices_preserve_state(void)
{
    const int initial[] = {11, 22};
    size_t count;
    for (count = 0; count <= 2; count += 2)
    {
        /* Arrange: exercise both empty and populated lists. */
        ListTestAdapter *list = make_list(initial, count);
        size_t indices[] = {count, count + 1, (size_t)-1};
        size_t i;
        for (i = 0; i < 3; ++i)
        {
            int value = 12345;
            /* Act / Assert */
            CHECK(list_test_get(list, indices[i], &value) == 0);
            CHECK(value == 12345);
            expect_values(list, initial, count);
            CHECK(list_test_remove(list, indices[i], &value) == 0);
            CHECK(value == 12345);
            expect_values(list, initial, count);
            if (indices[i] > count)
            {
                CHECK(list_test_insert(list, indices[i], 99) == 0);
                expect_values(list, initial, count);
            }
        }
        list_test_destroy(list);
    }
}

static void clear_and_reuse(void)
{
    /* Arrange */
    const int initial[] = {1, 2, 3};
    const int expected[] = {4, 5};
    ListTestAdapter *list = make_list(initial, 3);
    /* Act / Assert */
    list_test_clear(list);
    expect_values(list, NULL, 0);
    list_test_clear(list);
    expect_values(list, NULL, 0);
    CHECK(list_test_insert(list, 0, 4) == 1);
    CHECK(list_test_insert(list, 1, 5) == 1);
    expect_values(list, expected, 2);
    list_test_destroy(list);
}

static void independent_lists(void)
{
    /* Arrange */
    const int initial[] = {1, 2};
    const int expected[] = {1, 2, 3};
    ListTestAdapter *first = make_list(initial, 2);
    ListTestAdapter *second = make_list(initial, 2);
    /* Act */
    list_test_clear(first);
    list_test_destroy(first);
    CHECK(list_test_insert(second, 2, 3) == 1);
    /* Assert */
    expect_values(second, expected, 3);
    list_test_destroy(second);
}

static void repeated_growth_and_drain(void)
{
    /* Arrange */
    ListTestAdapter *list = make_list(NULL, 0);
    int expected[256];
    size_t round, i;
    for (i = 0; i < 256; ++i)
    {
        expected[i] = (int)(i % 128);
    }
    for (round = 0; round < 3; ++round)
    {
        /* Act / Assert: grow, then remove alternating heads and tails. */
        size_t begin = 0, end = 256;
        for (i = 0; i < 256; ++i)
        {
            CHECK(list_test_insert(list, i, expected[i]) == 1);
            expect_values(list, expected, i + 1);
        }
        for (i = 0; i < 256; ++i)
        {
            int removed = -1;
            size_t position = i % 2 == 0 ? 0 : end - begin - 1;
            int wanted = i % 2 == 0 ? expected[begin++] : expected[--end];
            CHECK(list_test_remove(list, position, &removed) == 1);
            CHECK(removed == wanted);
            expect_values(list, expected + begin, end - begin);
        }
    }
    list_test_destroy(list);
}

int main(int argc, char **argv)
{
    static const struct
    {
        const char *name;
        void (*run)(void);
    } cases[] = {{"linked_list.empty_list", empty_list},
                 {"linked_list.insert_positions", insert_positions},
                 {"linked_list.remove_positions", remove_positions},
                 {"linked_list.singleton_removal_and_reuse", singleton_removal_and_reuse},
                 {"linked_list.duplicates_and_char_boundaries", duplicates_and_char_boundaries},
                 {"linked_list.invalid_indices_preserve_state", invalid_indices_preserve_state},
                 {"linked_list.clear_and_reuse", clear_and_reuse},
                 {"linked_list.independent_lists", independent_lists},
                 {"linked_list.repeated_growth_and_drain", repeated_growth_and_drain}};
    size_t index;
    if (argc == 2)
    {
        for (index = 0; index < sizeof cases / sizeof cases[0]; ++index)
        {
            if (strcmp(argv[1], "--list") == 0)
            {
                puts(cases[index].name);
            }
            else if (strcmp(argv[1], cases[index].name) == 0)
            {
                active_test = cases[index].name;
                cases[index].run();
                printf("PASS: %s\n", active_test);
                return EXIT_SUCCESS;
            }
        }
        if (strcmp(argv[1], "--list") == 0)
        {
            return EXIT_SUCCESS;
        }
    }
    fprintf(stderr, "Usage: %s <test-name|--list>\n", argv[0]);
    return EXIT_FAILURE;
}

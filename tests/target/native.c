#include <assert.h>
#include <stdio.h>
#include <string.h>
#include <stdint.h>
#include <signal.h>
#include <sys/wait.h>
#include <unistd.h>

extern int64_t ark_fn_run(int64_t);
extern int64_t ark_fn_weighted(int64_t, int64_t, int64_t, int64_t, int64_t, int64_t, int64_t);
extern int64_t ark_fn_divide(int64_t, int64_t);
extern int64_t ark_fn_remainder(int64_t, int64_t);
extern int8_t ark_fn_add(int8_t, int8_t);
extern uint64_t ark_fn_product(uint64_t, uint64_t);
extern uint64_t ark_fn_maximum(void);
extern int64_t ark_fn_minimum(void);
extern _Bool ark_fn_safe(int64_t);
extern int32_t ark_fn_sum(int32_t);
extern void ark_fn_invoke(void);

static void check_trap(int scenario)
{
    pid_t child = fork();
    assert(child >= 0);
    if (!child)
    {
        switch (scenario)
        {
        case 0:
            ark_fn_add(127, 1);
            break;
        case 1:
            ark_fn_product(UINT64_MAX, 2);
            break;
        case 2:
            ark_fn_divide(INT64_MIN, -1);
            break;
        case 3:
            ark_fn_divide(1, 0);
            break;
        case 4:
            ark_fn_remainder(1, 0);
            break;
        }
        _exit(0);
    }
    int status;
    assert(waitpid(child, &status, 0) == child);
    assert(WIFSIGNALED(status) && WTERMSIG(status) == SIGILL);
}

static void seven_arguments(void)
{
    assert(ark_fn_weighted(1, 2, 3, 4, 5, 6, 7) == 140);
}

static void calls_and_branches(void)
{
    assert(ark_fn_run(7) == 140 && ark_fn_run(0) == -91);
}

static void loop(void)
{
    assert(ark_fn_sum(10) == 55);
}

static void signed_add(void)
{
    assert(ark_fn_add(-127, -1) == INT8_MIN);
}

static void unsigned_product(void)
{
    assert(ark_fn_product(UINT64_MAX, 1) == UINT64_MAX);
}

static void literal_limits(void)
{
    assert(ark_fn_maximum() == UINT64_MAX && ark_fn_minimum() == INT64_MIN);
}

static void minimum_remainder(void)
{
    assert(ark_fn_remainder(INT64_MIN, -1) == 0);
}

static void signed_division(void)
{
    assert(ark_fn_divide(-7, 3) == -2 && ark_fn_remainder(-7, 3) == -1);
}

static void short_circuit(void)
{
    assert(!ark_fn_safe(0) && ark_fn_safe(8));
}

static void void_call(void)
{
    ark_fn_invoke();
}

static void signed_overflow(void)
{
    check_trap(0);
}

static void unsigned_overflow(void)
{
    check_trap(1);
}

static void division_overflow(void)
{
    check_trap(2);
}

static void division_by_zero(void)
{
    check_trap(3);
}

static void remainder_by_zero(void)
{
    check_trap(4);
}

static const struct
{
    const char *name;
    void (*run)(void);
} cases[] = {
    {"backend.seven_arguments", seven_arguments},
    {"backend.calls_and_branches", calls_and_branches},
    {"backend.loop", loop},
    {"backend.signed_add", signed_add},
    {"backend.unsigned_product", unsigned_product},
    {"backend.literal_limits", literal_limits},
    {"backend.minimum_remainder", minimum_remainder},
    {"backend.signed_division", signed_division},
    {"backend.short_circuit", short_circuit},
    {"backend.void_call", void_call},
    {"backend.signed_overflow", signed_overflow},
    {"backend.unsigned_overflow", unsigned_overflow},
    {"backend.division_overflow", division_overflow},
    {"backend.division_by_zero", division_by_zero},
    {"backend.remainder_by_zero", remainder_by_zero},
};

int main(int argc, char **argv)
{
    if (argc != 2)
        return 2;
    int list = strcmp(argv[1], "--list") == 0;
    for (size_t k = 0; k < sizeof cases / sizeof cases[0]; ++k)
    {
        if (list)
            puts(cases[k].name);
        else if (strcmp(argv[1], cases[k].name) == 0)
        {
            cases[k].run();
            return 0;
        }
    }
    return list ? 0 : 2;
}

#ifndef ARKEN_CLASSES_H
#define ARKEN_CLASSES_H
#include "semantic.h"

/* Closed, borrowed metadata. A nonzero specialization is a host-interned
   identity for the complete tuple of concrete arguments. */
struct class_key
{
    const char *name;
    size_t specialization;
};
struct class_member
{
    const char *name;
    struct source_span site;
    bool public_access, is_static, method;
    struct class_key contained; /* By-value field, null name for primitive. */
};
struct concrete_class
{
    struct class_key key;
    struct source_span site;
    const struct class_member *members;
    size_t count;
};
struct class_table
{
    const struct concrete_class *classes;
    size_t count;
};
struct member_use
{
    const char *name;
    struct source_span site;
};
bool validate_classes(struct class_table table, struct semantic_error *error);
/* Use a validated table. Caller is a class pointer from that table or NULL.
   Every intermediate path element must be a composed field.
   A method query represents a direct call, never a callable value. */
const struct class_member *resolve_member(struct class_table table, struct class_key receiver,
                                          const struct concrete_class *caller, bool static_receiver,
                                          const struct member_use *path, size_t length, bool call,
                                          struct semantic_error *error);
/* Constructor-internal writes in order, before exposing the object. */
bool check_construction(const struct concrete_class *owner, const struct member_use *writes,
                        size_t count, struct source_span exposure, struct semantic_error *error);
#endif

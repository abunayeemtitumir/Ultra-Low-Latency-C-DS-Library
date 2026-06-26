#ifndef DS_LIST_H
#define DS_LIST_H

#include <stdbool.h>
#include <stddef.h>

#include "ds_common.h"

#ifdef __cplusplus
extern "C" {
#endif

typedef struct ds_list_head {
    struct ds_list_head *next;
    struct ds_list_head *prev;
} ds_list_head;

static inline void ds_list_init(ds_list_head *head)
{
    head->next = head;
    head->prev = head;
}

static inline bool ds_list_empty(const ds_list_head *head)
{
    return head->next == head;
}

static inline void ds_list_insert_between(ds_list_head *prev, ds_list_head *next, ds_list_head *node)
{
    node->next = next;
    node->prev = prev;
    prev->next = node;
    next->prev = node;
}

static inline void ds_list_push_front(ds_list_head *head, ds_list_head *node)
{
    ds_list_insert_between(head, head->next, node);
}

static inline void ds_list_push_back(ds_list_head *head, ds_list_head *node)
{
    ds_list_insert_between(head->prev, head, node);
}

static inline void ds_list_remove(ds_list_head *node)
{
    ds_list_head *prev = node->prev;
    ds_list_head *next = node->next;
    prev->next = next;
    next->prev = prev;
    node->next = node;
    node->prev = node;
}

static inline void ds_list_replace(ds_list_head *old_node, ds_list_head *new_node)
{
    new_node->next = old_node->next;
    new_node->prev = old_node->prev;
    old_node->prev->next = new_node;
    old_node->next->prev = new_node;
    old_node->next = old_node;
    old_node->prev = old_node;
}

static inline void ds_list_splice(ds_list_head *list, ds_list_head *head)
{
    if (ds_list_empty(list)) {
        return;
    }

    ds_list_head *first = list->next;
    ds_list_head *last = list->prev;
    ds_list_head *at = head->next;

    first->prev = head;
    head->next = first;

    last->next = at;
    at->prev = last;
}

#define ds_list_entry(ptr, type, member) DS_CONTAINER_OF(ptr, type, member)

#define ds_list_for_each(pos, head) \
    for (pos = (head)->next; pos != (head); pos = pos->next)

#define ds_list_for_each_safe(pos, n, head) \
    for (pos = (head)->next, n = pos->next; pos != (head); pos = n, n = pos->next)

#ifdef __cplusplus
}
#endif

#endif /* DS_LIST_H */

#include "hook.h"

#include <stdlib.h>

void hook_chain_init(hook_chain_t *chain)
{
    chain->head = NULL;
    chain->tail = NULL;
    chain->next_id = 1;
}

hook_entry_t *hook_install(hook_chain_t *chain, message_hook_fn function,
                           void *user)
{
    hook_entry_t *entry;

    if (chain == NULL || function == NULL) {
        return NULL;
    }
    entry = calloc(1, sizeof(*entry));
    if (entry == NULL) {
        return NULL;
    }
    entry->id = chain->next_id++;
    entry->function = function;
    entry->user = user;
    if (chain->tail == NULL) {
        chain->head = entry;
    } else {
        chain->tail->next = entry;
    }
    chain->tail = entry;
    return entry;
}

void hook_remove(hook_chain_t *chain, hook_entry_t *entry)
{
    hook_entry_t *current;
    hook_entry_t *previous = NULL;

    if (chain == NULL || entry == NULL) {
        return;
    }
    current = chain->head;
    while (current != NULL && current != entry) {
        previous = current;
        current = current->next;
    }
    if (current == NULL) {
        return;
    }
    if (previous == NULL) {
        chain->head = current->next;
    } else {
        previous->next = current->next;
    }
    if (chain->tail == current) {
        chain->tail = previous;
    }
    free(current);
}

void hook_clear(hook_chain_t *chain)
{
    hook_entry_t *current;

    if (chain == NULL) {
        return;
    }
    current = chain->head;
    while (current != NULL) {
        hook_entry_t *next = current->next;
        free(current);
        current = next;
    }
    chain->head = NULL;
    chain->tail = NULL;
}

int hook_call_next(hook_chain_t *chain, hook_entry_t *current,
                   message_t *message)
{
    hook_entry_t *next = current != NULL ? current->next : chain->head;

    if (next == NULL) {
        return 0;
    }
    return next->function(chain, next, message);
}

int hook_dispatch(hook_chain_t *chain, message_t *message)
{
    if (chain == NULL || chain->head == NULL) {
        return 0;
    }
    return chain->head->function(chain, chain->head, message);
}

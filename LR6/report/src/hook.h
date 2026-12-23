#ifndef LR6_HOOK_H
#define LR6_HOOK_H

#include "message.h"

typedef struct hook_entry hook_entry_t;
typedef struct hook_chain hook_chain_t;

typedef int (*message_hook_fn)(hook_chain_t *chain, hook_entry_t *self,
                               message_t *message);

struct hook_entry {
    unsigned long id;
    message_hook_fn function;
    void *user;
    hook_entry_t *next;
};

struct hook_chain {
    hook_entry_t *head;
    hook_entry_t *tail;
    unsigned long next_id;
};

void hook_chain_init(hook_chain_t *chain);
hook_entry_t *hook_install(hook_chain_t *chain, message_hook_fn function,
                           void *user);
void hook_remove(hook_chain_t *chain, hook_entry_t *entry);
void hook_clear(hook_chain_t *chain);
int hook_dispatch(hook_chain_t *chain, message_t *message);
int hook_call_next(hook_chain_t *chain, hook_entry_t *current,
                   message_t *message);

#endif

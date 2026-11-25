#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "hook.h"

typedef struct {
    char order[32];
    size_t length;
    int count;
} hook_state_t;

static int hook_a(hook_chain_t *chain, hook_entry_t *self, message_t *message)
{
    hook_state_t *state = self->user;

    (void)message;
    state->order[state->length++] = 'A';
    state->count++;
    return hook_call_next(chain, self, message);
}

static int hook_b(hook_chain_t *chain, hook_entry_t *self, message_t *message)
{
    hook_state_t *state = self->user;

    (void)message;
    state->order[state->length++] = 'B';
    state->count++;
    return hook_call_next(chain, self, message);
}

int main(void)
{
    hook_chain_t chain;
    hook_state_t state;
    hook_entry_t *first;
    hook_entry_t *second;
    message_t message;
    int failures = 0;

    memset(&state, 0, sizeof(state));
    memset(&message, 0, sizeof(message));
    hook_chain_init(&chain);
    first = hook_install(&chain, hook_a, &state);
    second = hook_install(&chain, hook_b, &state);
    if (first == NULL || second == NULL) {
        fprintf(stderr, "FAIL: install\n");
        return EXIT_FAILURE;
    }
    hook_dispatch(&chain, &message);
    if (strcmp(state.order, "AB") != 0 || state.count != 2) {
        fprintf(stderr, "FAIL: order %s count=%d\n", state.order, state.count);
        failures++;
    }
    memset(state.order, 0, sizeof(state.order));
    state.length = 0;
    state.count = 0;
    hook_remove(&chain, first);
    hook_dispatch(&chain, &message);
    if (strcmp(state.order, "B") != 0 || state.count != 1) {
        fprintf(stderr, "FAIL: remove %s count=%d\n", state.order, state.count);
        failures++;
    }
    hook_clear(&chain);
    if (chain.head != NULL || chain.tail != NULL) {
        fprintf(stderr, "FAIL: clear\n");
        failures++;
    }
    return failures == 0 ? EXIT_SUCCESS : EXIT_FAILURE;
}

#include "core.h"
#include <stdlib.h>
#include <string.h>

enum QueueKind { HEAP, LIST, LINKED, CIRCULAR, DOUBLY, CIRCULAR_DOUBLY, STATIC_QUEUE };
typedef struct Link { CoreItem value; struct Link *next, *prev; } Link;
typedef struct Slot { CoreItem value; int next; } Slot;
struct CoreQueue {
    enum QueueKind kind;
    int size;
    CoreItem items[256];
    Link *head, *tail;
    Slot slots[256];
    int first, free_slot;
};
/* Leaves are inserted in symbol order before any parent is inserted.
 * (freq, sequence) is therefore equivalent to Python's
 * (freq, 0, symbol) / (freq, 1, parent_order) priority. */
static int less(CoreItem a, CoreItem b) {
    return a.freq < b.freq || (a.freq == b.freq && a.sequence < b.sequence);
}
int core_queue_create(const char *kind, CoreQueue **queue) {
    static const char *names[] = {"heap", "list", "linked", "circular", "doubly", "circular_doubly", "static"};
    *queue = NULL;
    int k = 0;
    if (!kind) return HUF_E_QUEUE;
    while (k < 7 && strcmp(kind, names[k])) ++k;
    if (k == 7) return HUF_E_QUEUE;
    CoreQueue *q = calloc(1, sizeof *q);
    if (!q) return HUF_E_MEMORY;
    q->kind = (enum QueueKind)k; q->first = -1; q->free_slot = 0;
    for (int i = 0; i < 256; ++i) q->slots[i].next = i == 255 ? -1 : i + 1;
    *queue = q; return HUF_OK;
}
void core_queue_free(CoreQueue *q) {
    if (!q) return;
    if (q->kind >= LINKED && q->kind <= CIRCULAR_DOUBLY) {
        Link *n = q->head;
        for (int i = 0; i < q->size; ++i) { Link *next = n->next; free(n); n = next; }
    }
    free(q);
}
int core_queue_size(const CoreQueue *q) { return q->size; }
static void heap_push(CoreQueue *q, CoreItem item) {
    int i = q->size;
    while (i && less(item, q->items[(i - 1) / 2])) {
        q->items[i] = q->items[(i - 1) / 2]; i = (i - 1) / 2;
    }
    q->items[i] = item;
}
static CoreItem heap_pop(CoreQueue *q) {
    CoreItem result = q->items[0], last = q->items[q->size - 1];
    int i = 0, remaining = q->size - 1;
    while (2 * i + 1 < remaining) {
        int child = 2 * i + 1;
        if (child + 1 < remaining && less(q->items[child + 1], q->items[child])) ++child;
        if (!less(q->items[child], last)) break;
        q->items[i] = q->items[child]; i = child;
    }
    if (remaining) q->items[i] = last;
    return result;
}
static int link_push(CoreQueue *q, CoreItem item) {
    int circular = q->kind == CIRCULAR || q->kind == CIRCULAR_DOUBLY;
    int doubly = q->kind == DOUBLY || q->kind == CIRCULAR_DOUBLY;
    Link *n = calloc(1, sizeof *n);
    if (!n) return HUF_E_MEMORY;
    n->value = item;
    if (!q->head) q->head = q->tail = n;
    else if (less(item, q->head->value)) {
        n->next = q->head;
        if (doubly) q->head->prev = n;
        q->head = n;
    } else {
        Link *previous;
        if (doubly) {
            previous = q->tail;
            while (previous != q->head && less(item, previous->value)) previous = previous->prev;
        } else {
            previous = q->head;
            while (previous != q->tail && !less(item, previous->next->value)) previous = previous->next;
        }
        n->next = previous->next;
        if (doubly) {
            n->prev = previous;
            if (n->next) n->next->prev = n;
        }
        previous->next = n;
        if (previous == q->tail) q->tail = n;
    }
    if (circular) {
        q->tail->next = q->head;
        if (doubly) q->head->prev = q->tail;
    }
    return HUF_OK;
}
int core_queue_push(CoreQueue *q, CoreItem item) {
    if (q->size == 256) return HUF_E_LIMIT;
    if (q->kind == HEAP) heap_push(q, item);
    else if (q->kind == LIST) {
        /* Ordered contiguous table. Minimum is at the last slot. */
        int i = q->size;
        while (i && less(q->items[i - 1], item)) { q->items[i] = q->items[i - 1]; --i; }
        q->items[i] = item;
    } else if (q->kind == STATIC_QUEUE) {
        int previous = -1, current = q->first;
        while (current != -1 && !less(item, q->slots[current].value)) {
            previous = current; current = q->slots[current].next;
        }
        int slot = q->free_slot;
        if (slot == -1) return HUF_E_LIMIT;
        q->free_slot = q->slots[slot].next;
        q->slots[slot].value = item; q->slots[slot].next = current;
        if (previous == -1) q->first = slot;
        else q->slots[previous].next = slot;
    } else {
        int rc = link_push(q, item);
        if (rc) return rc;
    }
    ++q->size; return HUF_OK;
}
int core_queue_pop(CoreQueue *q, CoreItem *item) {
    if (!q->size) return HUF_E_ARGUMENT;
    if (q->kind == HEAP) *item = heap_pop(q);
    else if (q->kind == LIST) *item = q->items[q->size - 1];
    else if (q->kind == STATIC_QUEUE) {
        int slot = q->first;
        *item = q->slots[slot].value; q->first = q->slots[slot].next;
        q->slots[slot].next = q->free_slot; q->free_slot = slot;
    } else {
        Link *n = q->head; *item = n->value;
        if (q->size == 1) q->head = q->tail = NULL;
        else {
            int circular = q->kind == CIRCULAR || q->kind == CIRCULAR_DOUBLY;
            int doubly = q->kind == DOUBLY || q->kind == CIRCULAR_DOUBLY;
            q->head = n->next;
            if (circular) q->tail->next = q->head;
            if (doubly) q->head->prev = circular ? q->tail : NULL;
        }
        free(n);
    }
    --q->size; return HUF_OK;
}

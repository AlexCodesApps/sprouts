#include "sprouts.h"
#include <stddef.h>
#include <stdlib.h>

#define ASMDECL __attribute__((naked))

#define STACK_SIZE (1024 * 1024)

struct SproutEventLoop {
	void * base_rsp;
	Sprout * head;
	Sprout * tail;
	size_t remaining;
	size_t count;
};

struct Sprout {
	SproutEventLoop * loop;
	void * stack;
	void * rsp;
	size_t stack_size;
	Sprout * next;
	void * payload;
	unsigned char finished;
};

SproutEventLoop * sprout_get_event_loop(Sprout * sprout) {
	return sprout->loop;
}

typedef enum {
	SPROUT_YIELD,
	SPROUT_YIELD_EXIT,
} SproutYieldCode;

void restore_context(void * rsp);
void save_context(Sprout * sprout, SproutYieldCode code);

ASMDECL void start_save_context(SproutEventLoop * loop) {
	asm(
		"pushq %rbp\n"
		"pushq %rbx\n"
		"pushq %r12\n"
		"pushq %r13\n"
		"pushq %r14\n"
		"pushq %r15\n"
		"movq %rsp, (%rdi)\n"
		"jmp start_switch_context\n");
}

ASMDECL void start_restore_context(void * rsp) {
	asm(
		"movq %rdi, %rsp\n"
		"popq %r15\n"
		"popq %r14\n"
		"popq %r13\n"
		"popq %r12\n"
		"popq %rbx\n"
		"popq %rbp\n"
		"ret\n");
}

void start_switch_context(SproutEventLoop * loop) {
	if (!loop->head)
		start_restore_context(loop->base_rsp);
	Sprout * nsprout = loop->head;
	if (nsprout == loop->tail)
		loop->tail = NULL;
	loop->head = nsprout->next;
	nsprout->next = NULL;
	restore_context(nsprout->rsp);
}

void switch_context(Sprout * sprout, void * rsp, SproutYieldCode code) {
	SproutEventLoop * loop = sprout->loop;
	if (!loop->head) {
		switch (code) {
		case SPROUT_YIELD:
			restore_context(rsp);
		case SPROUT_YIELD_EXIT:
			sprout->finished = 1;
			--loop->remaining;
			break;
		}
		start_restore_context(loop->base_rsp);
	}
	switch (code) {
	case SPROUT_YIELD:
		sprout->rsp = rsp;
		loop->tail->next = sprout;
		loop->tail = sprout;
		break;
	case SPROUT_YIELD_EXIT:
		sprout->finished = 1;
		--loop->remaining;
		break;
	}
	if (!loop->count) {
		start_restore_context(loop->base_rsp);
	}
	Sprout * nsprout = loop->head;
	loop->head = nsprout->next;
	nsprout->next = NULL;
	--loop->count;
	restore_context(nsprout->rsp);
}

ASMDECL void save_context(Sprout * sprout, SproutYieldCode code) {
	asm(
		"pushq %rdi\n"
		"pushq %rbp\n"
		"pushq %rbx\n"
		"pushq %r12\n"
		"pushq %r13\n"
		"pushq %r14\n"
		"pushq %r15\n"
		"movq %rsi, %rdx\n"
		"movq %rsp, %rsi\n"
		"jmp switch_context\n"
	);
}

ASMDECL void restore_context(void * rsp) {
	asm(
		"movq %rdi, %rsp\n"
		"popq %r15\n"
		"popq %r14\n"
		"popq %r13\n"
		"popq %r12\n"
		"popq %rbx\n"
		"popq %rbp\n"
		"popq %rdi\n"
		"movq %r13, %rdx\n"
		"movq %r12, %rsi\n"
		"ret\n"
	);
}

void sprout_yield(Sprout * self) {
	save_context(self, SPROUT_YIELD);
}

SproutEventLoop * sprout_event_loop_create() {
	SproutEventLoop * loop = malloc(sizeof(SproutEventLoop));
	if (!loop)
		return NULL;
	loop->base_rsp = NULL;
	loop->head = NULL;
	loop->tail = NULL;
	loop->count = 0;
	loop->remaining = 0;
	return loop;
}

static void sprout_entry(Sprout * sprout, SproutEntry entry, void * data) {
	sprout->payload = entry(sprout, data);
	save_context(sprout, SPROUT_YIELD_EXIT);
}

Sprout * sprout_create(SproutEventLoop * loop, SproutEntry entry, void * data) {
	Sprout * sprout = malloc(sizeof(Sprout));
	if (!sprout)
		return NULL;
	void ** stack = malloc(STACK_SIZE);
	if (!stack) {
		free(sprout);
		return NULL;
	}
	sprout->loop = loop;
	sprout->next = NULL;
	sprout->stack = stack;
	sprout->stack_size = STACK_SIZE;
	sprout->finished = 0;
	sprout->payload = NULL;
	void ** top = (void **)((unsigned char *)stack + STACK_SIZE);
	stack = top;
	*(--stack) = sprout_entry;
	*(--stack) = sprout;
	*(--stack) = 0;
	*(--stack) = 0;
	*(--stack) = entry;
	*(--stack) = data;
	*(--stack) = 0;
	*(--stack) = 0;
	sprout->rsp = stack;
	if (!loop->head) {
		loop->head = sprout;
	} else {
		loop->tail->next = sprout;
	}
	loop->tail = sprout;
	++loop->remaining;
	return sprout;
}

static inline void pump_loop(SproutEventLoop * loop) {
	loop->count = loop->remaining;
	start_save_context(loop);
}

int sprout_event_loop_is_empty(SproutEventLoop * loop) {
	return loop->remaining == 0;
}

int sprout_event_loop_pump(SproutEventLoop * loop) {
	pump_loop(loop);
	return loop->remaining != 0;
}

void sprout_event_loop_run(SproutEventLoop * loop) {
	while (loop->head) {
		pump_loop(loop);
	}
}

static void destroy_sprout(Sprout * sprout) {
	free(sprout->stack);
	free(sprout);
}

void sprout_event_loop_destroy(SproutEventLoop * loop) {
	Sprout * head = loop->head;
	while (head) {
		Sprout * sprout = head;
		head = head->next;
		destroy_sprout(sprout);
	}
	free(loop);
}

void * sprout_wait(Sprout * sprout) {
	while (!sprout->finished) {
		pump_loop(sprout->loop);
	}
	void * payload = sprout->payload;
	destroy_sprout(sprout);
	return payload;
}

int sprout_is_finished(Sprout * sprout) {
	return sprout->finished;
}

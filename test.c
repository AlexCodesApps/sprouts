#include <stdio.h>
#include <assert.h>
#include "sprouts.h"

void * f1(Sprout * sp, void * data) {
	assert(data == (void *)0x1);
	printf("f1 %p\n", data);
	for (int i = 0; i < 20; i++) {
		printf("f1 %d\n", i);
		sprout_yield(sp);
	}
	return NULL;
}

void * f2(Sprout * sp, void * data) {
	printf("f2 data %p\n", data);
	assert(data == (void *)0x2);
	for (int i = 0; i < 21; i++) {
		printf("f2 %d\n", i);
		sprout_yield(sp);
	}
	return NULL;
}

void * f3(Sprout * sp, void * data) {
	printf("f3 data %p\n", data);
	assert(data == (void *)0x3);
	for (int i = 0; i < 22; i++) {
		printf("f3 %d\n", i);
		sprout_yield(sp);
	}
	return NULL;
}

int main(void) {
	SproutEventLoop * loop = sprout_event_loop_create();
	assert(loop);
	Sprout * sp = sprout_create(loop, f1, (void *)0x1);
	assert(sp);
	Sprout * sp2 = sprout_create(loop, f2, (void *)0x2);
	assert(sp2);
	Sprout * sp3 = sprout_create(loop, f3, (void *)0x3);
	assert(sp3);
	sprout_wait(sp);
	printf("f1 done\n");
	sprout_event_loop_run(loop);
	sprout_wait(sp2);
	sprout_wait(sp3);
	sprout_event_loop_destroy(loop);
}

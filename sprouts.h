#ifndef SPROUTS_H
#define SPROUTS_H

typedef struct SproutEventLoop SproutEventLoop;
typedef struct Sprout Sprout;
typedef void *(*SproutEntry)(Sprout * self, void *);

SproutEventLoop * sprout_event_loop_create();
/* destroys all sprouts inside */
void sprout_event_loop_destroy(SproutEventLoop * loop);
int sprout_event_loop_is_empty(SproutEventLoop * loop);
/* returns 0 when empty */
int sprout_event_loop_pump(SproutEventLoop * loop);
void sprout_event_loop_run(SproutEventLoop * loop);
Sprout * sprout_create(SproutEventLoop * loop, SproutEntry entry, void * data);
SproutEventLoop * sprout_get_event_loop(Sprout * sprout);
void sprout_yield(Sprout * self);
int sprout_is_finished(Sprout * sprout);
/* frees sprout */
void * sprout_wait(Sprout * sprout);

#endif

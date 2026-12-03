/*
 * This file is part of Darling.
 *
 * Copyright (C) 2026 Darling developers
 *
 * Darling is free software: you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation, either version 3 of the License, or
 * (at your option) any later version.
 *
 * Darling is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 * GNU General Public License for more details.
 *
 * You should have received a copy of the GNU General Public License
 * along with Darling.  If not, see <http://www.gnu.org/licenses/>.
 */

/*
 * _CFRunLoopIsCurrent (private CoreFoundation SPI): true only for the run loop of the calling thread, false for NULL, for the
 * run loop of another thread and for a thread's own loop seen from another thread. CFRunLoopTimerSetNextFireDate on a timer that
 * belongs to another thread's run loop wakes that loop without creating a run loop for the calling thread (it used
 * CFRunLoopGetCurrent, which creates one).
 */
#import <Foundation/Foundation.h>
#include <pthread.h>

extern Boolean _CFRunLoopIsCurrent(CFRunLoopRef rl);
extern CFRunLoopRef _CFRunLoopGet0b(pthread_t t);

static int failures;
#define CHECK(cond, ...) do { if (cond) printf("PASS "); else { printf("FAIL "); failures++; } printf(__VA_ARGS__); printf("\n"); } while (0)

static CFRunLoopRef workerLoop;
static Boolean workerSeesOwn, workerSeesMain;

static void *worker(void *arg)
{
	workerLoop = (CFRunLoopRef)CFRetain(CFRunLoopGetCurrent());
	workerSeesOwn = _CFRunLoopIsCurrent(CFRunLoopGetCurrent());
	workerSeesMain = _CFRunLoopIsCurrent(CFRunLoopGetMain());
	return NULL;
}

static CFRunLoopTimerRef sharedTimer;
static CFRunLoopRef workerLoopAfterTimer;

static void *timerWorker(void *arg)
{
	CFRunLoopTimerSetNextFireDate(sharedTimer, CFAbsoluteTimeGetCurrent() + 1000);
	workerLoopAfterTimer = _CFRunLoopGet0b(pthread_self());
	return NULL;
}

int main(void)
{
	@autoreleasepool {
		CHECK(_CFRunLoopIsCurrent(CFRunLoopGetCurrent()), "the current thread's loop is current");
		CHECK(!_CFRunLoopIsCurrent(NULL), "NULL is not current");
		pthread_t t;
		pthread_create(&t, NULL, worker, NULL);
		pthread_join(t, NULL);
		CHECK(workerSeesOwn, "a worker sees its own loop as current");
		CHECK(!workerSeesMain, "a worker does not see the main loop as current");
		CHECK(!_CFRunLoopIsCurrent(workerLoop), "the main thread does not see a worker's loop as current");
		sharedTimer = CFRunLoopTimerCreateWithHandler(NULL, CFAbsoluteTimeGetCurrent() + 1000, 0, 0, 0, ^(CFRunLoopTimerRef t) {});
		CFRunLoopAddTimer(CFRunLoopGetCurrent(), sharedTimer, kCFRunLoopDefaultMode);
		pthread_t t2;
		pthread_create(&t2, NULL, timerWorker, NULL);
		pthread_join(t2, NULL);
		CHECK(workerLoopAfterTimer == NULL, "re-arming another loop's timer creates no run loop for the calling thread");
	}
	printf("%s\n", failures ? "FAILED" : "PASS: _CFRunLoopIsCurrent");
	return failures != 0;
}

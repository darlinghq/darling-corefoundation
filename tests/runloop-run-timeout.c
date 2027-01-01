// Copyright (C) 2026 Lubos Dolezel
//
// CFRunLoopRunInMode: a run ends at its time limit, not before, also while signals interrupt the thread; a
// source signalled by another thread and a run loop timer are served during a run with a limit.
// See runloop-run-timeout.md.
#include <CoreFoundation/CoreFoundation.h>
#include <mach/mach_time.h>
#include <pthread.h>
#include <signal.h>
#include <stdio.h>
#include <string.h>
#include <sys/time.h>
#include <unistd.h>

static int failures;
static volatile int performed, fired, signals;

static double now(void)
{
	static mach_timebase_info_data_t base;

	if (!base.denom)
		mach_timebase_info(&base);
	return (double)mach_absolute_time() * base.numer / base.denom / 1e9;
}

static void check(int ok, const char *what, double elapsed, int result)
{
	printf("%s %s (%.1f ms, result %d)\n", ok ? "PASS" : "FAIL", what, elapsed * 1000.0, result);
	if (!ok)
		failures++;
}

static void perform(void *info)
{
	performed++;
}

static void timer_fired(CFRunLoopTimerRef timer, void *info)
{
	fired++;
}

static void on_alarm(int sig)
{
	signals++;
}

struct waker {
	CFRunLoopRef loop;
	CFRunLoopSourceRef source;
};

static void *wake(void *arg)
{
	struct waker *w = arg;

	usleep(50000);
	CFRunLoopSourceSignal(w->source);
	CFRunLoopWakeUp(w->loop);
	return NULL;
}

int main(void)
{
	CFRunLoopRef loop = CFRunLoopGetCurrent();
	CFRunLoopSourceContext context;
	CFRunLoopSourceRef source;
	CFRunLoopTimerRef timer;
	struct waker w;
	pthread_t thread;
	struct sigaction action;
	struct itimerval interval;
	double start, elapsed;
	int result, i;

	memset(&context, 0, sizeof(context));
	context.perform = perform;
	source = CFRunLoopSourceCreate(NULL, 0, &context);
	CFRunLoopAddSource(loop, source, kCFRunLoopDefaultMode);

	/* short and longer limits, one of them not a whole number of milliseconds */
	{
		static const double limits[] = { 0.0005, 0.0167, 0.1, 0.5 };

		for (i = 0; i < 4; i++) {
			start = now();
			result = CFRunLoopRunInMode(kCFRunLoopDefaultMode, limits[i], false);
			elapsed = now() - start;
			check(result == kCFRunLoopRunTimedOut && elapsed >= limits[i] && elapsed < limits[i] + 0.25,
			      "the run ends at its limit", elapsed, result);
		}
	}

	/* many short runs, as an event loop polls */
	start = now();
	for (i = 0; i < 100; i++)
		result = CFRunLoopRunInMode(kCFRunLoopDefaultMode, 0.005, false);
	elapsed = now() - start;
	check(result == kCFRunLoopRunTimedOut && elapsed >= 0.5 && elapsed < 2.5, "100 runs of 5 ms", elapsed, result);

	w.loop = loop;
	w.source = source;
	pthread_create(&thread, NULL, wake, &w);
	start = now();
	result = CFRunLoopRunInMode(kCFRunLoopDefaultMode, 5.0, true);
	elapsed = now() - start;
	pthread_join(thread, NULL);
	check(result == kCFRunLoopRunHandledSource && performed == 1 && elapsed >= 0.04 && elapsed < 1.0,
	      "another thread's source ends a run early", elapsed, result);

	timer = CFRunLoopTimerCreate(NULL, CFAbsoluteTimeGetCurrent() + 0.02, 0.02, 0, 0, timer_fired, NULL);
	CFRunLoopAddTimer(loop, timer, kCFRunLoopDefaultMode);
	start = now();
	result = CFRunLoopRunInMode(kCFRunLoopDefaultMode, 0.21, false);
	elapsed = now() - start;
	CFRunLoopTimerInvalidate(timer);
	CFRelease(timer);
	check(result == kCFRunLoopRunTimedOut && fired >= 5 && fired <= 11 && elapsed >= 0.21 && elapsed < 0.5,
	      "a repeating timer fires during a run", elapsed, result);

	/* a signal every 10 ms must not start the limit over */
	memset(&action, 0, sizeof(action));
	action.sa_handler = on_alarm;
	sigaction(SIGALRM, &action, NULL);
	memset(&interval, 0, sizeof(interval));
	interval.it_value.tv_usec = interval.it_interval.tv_usec = 10000;
	setitimer(ITIMER_REAL, &interval, NULL);
	start = now();
	result = CFRunLoopRunInMode(kCFRunLoopDefaultMode, 0.3, false);
	elapsed = now() - start;
	memset(&interval, 0, sizeof(interval));
	setitimer(ITIMER_REAL, &interval, NULL);
	check(result == kCFRunLoopRunTimedOut && signals > 5 && elapsed >= 0.3 && elapsed < 0.6,
	      "a run with signals ends at its limit", elapsed, result);

	printf("%d failures\n", failures);
	return failures != 0;
}

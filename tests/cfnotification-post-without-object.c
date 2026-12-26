// Which observers of the local center get a notification that is posted without an object, with their object and with another one.
#include <CoreFoundation/CoreFoundation.h>
#include <stdio.h>

static int calls, failures;

static void callback(CFNotificationCenterRef center, void *observer, CFNotificationName name, const void *object, CFDictionaryRef userInfo)
{
	calls++;
}

int main(void)
{
	CFNotificationCenterRef center = CFNotificationCenterGetLocalCenter();
	CFStringRef name = CFSTR("DarlingWithoutObject");
	static const int one, two;
	const void *objects[] = { NULL, &one, &two };
	const char *labels[] = { "no object", "object 1", "object 2" };

	for (int named = 0; named < 2; named++)
		for (int wanted = 0; wanted < 3; wanted++)
			for (int posted = 0; posted < 3; posted++) {
				CFNotificationCenterAddObserver(center, &calls, callback, named ? name : NULL, objects[wanted], CFNotificationSuspensionBehaviorDeliverImmediately);
				calls = 0;
				CFNotificationCenterPostNotification(center, name, objects[posted], NULL, true);
				CFNotificationCenterRemoveObserver(center, &calls, NULL, NULL);

				int expected = wanted == 0 || wanted == posted;
				if (calls != expected) {
					printf("FAIL: observer %s a name for %s, posted with %s: %d calls instead of %d\n", named ? "with" : "without",
						labels[wanted], labels[posted], calls, expected);
					failures++;
				}
			}
	puts(failures ? "FAILED" : "PASS");
	return failures != 0;
}

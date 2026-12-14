// Guest test: an observer registered without a name observes every name, and removing a named observer
// of the same owner does not crash on it (CFNotificationCenterRemoveObserver compared the NULL name).
#include <CoreFoundation/CoreFoundation.h>
#include <stdio.h>

extern const CFStringRef kCFNotificationAnyName, kCFNotificationAnyObject; // exported, declared in no public header

static int failures;
static int wildcardHits, namedHits;

static void expect(const char *label, int ok)
{
	printf("%s %s\n", ok ? "PASS" : "FAIL", label);
	failures += !ok;
}

static void wildcardCallback(CFNotificationCenterRef c, void *o, CFNotificationName n, const void *obj, CFDictionaryRef u) { wildcardHits++; }
static void namedCallback(CFNotificationCenterRef c, void *o, CFNotificationName n, const void *obj, CFDictionaryRef u) { namedHits++; }

int main(void)
{
	CFNotificationCenterRef center = CFNotificationCenterGetLocalCenter();
	int owner;
	CFNotificationCenterAddObserver(center, &owner, wildcardCallback, NULL, NULL, CFNotificationSuspensionBehaviorDeliverImmediately);
	CFNotificationCenterAddObserver(center, &owner, namedCallback, CFSTR("DarlingNamed"), NULL, CFNotificationSuspensionBehaviorDeliverImmediately);

	CFNotificationCenterPostNotification(center, CFSTR("DarlingOther"), NULL, NULL, true);
	expect("observer without a name sees another name", wildcardHits == 1 && namedHits == 0);

	CFNotificationCenterRemoveObserver(center, &owner, CFSTR("DarlingNamed"), NULL); // crashed before
	CFNotificationCenterPostNotification(center, CFSTR("DarlingNamed"), NULL, NULL, true);
	expect("the named observer is gone, the nameless one stays", wildcardHits == 2 && namedHits == 0);

	CFNotificationCenterRemoveObserver(center, &owner, NULL, NULL);

	// kCFNotificationAnyName / kCFNotificationAnyObject are taken as wildcards (decision pending Mac probe X21).
	int other;
	wildcardHits = 0;
	CFNotificationCenterAddObserver(center, &other, wildcardCallback, kCFNotificationAnyName, kCFNotificationAnyObject, CFNotificationSuspensionBehaviorDeliverImmediately);
	CFNotificationCenterPostNotification(center, CFSTR("DarlingOther"), &owner, NULL, true);
	expect("an observer of AnyName/AnyObject receives another name and object", wildcardHits == 1);
	CFNotificationCenterRemoveObserver(center, &other, kCFNotificationAnyName, kCFNotificationAnyObject);
	CFNotificationCenterPostNotification(center, CFSTR("DarlingOther"), &owner, NULL, true);
	expect("removing it with the same sentinels removes it", wildcardHits == 1);
	return failures ? 1 : 0;
}

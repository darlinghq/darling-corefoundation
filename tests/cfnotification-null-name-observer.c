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

	// Mac probe X21 (macOS 26.1): the sentinels are non-NULL strings holding their own names and act as wildcards.
	expect("the sentinels are non-NULL", kCFNotificationAnyName != NULL && kCFNotificationAnyObject != NULL);
	expect("the sentinels hold their own names", CFEqual(kCFNotificationAnyName, CFSTR("kCFNotificationAnyName")) && CFEqual(kCFNotificationAnyObject, CFSTR("kCFNotificationAnyObject")));
	int a, b;
	CFNotificationCenterAddObserver(center, &a, wildcardCallback, kCFNotificationAnyName, NULL, CFNotificationSuspensionBehaviorDeliverImmediately);
	wildcardHits = 0;
	CFNotificationCenterPostNotification(center, CFSTR("X18Test"), NULL, NULL, true);
	CFNotificationCenterPostNotification(center, CFSTR("X18Test"), CFSTR("an object"), NULL, true);
	expect("AnyName observer gets X18Test with a NULL and with a CFString object", wildcardHits == 2);
	CFNotificationCenterRemoveObserver(center, &a, NULL, NULL);

	namedHits = 0;
	CFNotificationCenterAddObserver(center, &a, namedCallback, CFSTR("X18Test"), kCFNotificationAnyObject, CFNotificationSuspensionBehaviorDeliverImmediately);
	CFNotificationCenterPostNotification(center, CFSTR("X18Test"), NULL, NULL, true);
	CFNotificationCenterPostNotification(center, CFSTR("X18Test"), CFSTR("an object"), NULL, true);
	expect("AnyObject observer on X18Test gets both", namedHits == 2);
	CFNotificationCenterRemoveObserver(center, &a, NULL, NULL);

	wildcardHits = namedHits = 0;
	CFNotificationCenterAddObserver(center, &a, wildcardCallback, CFSTR("X18Test"), NULL, CFNotificationSuspensionBehaviorDeliverImmediately);
	CFNotificationCenterAddObserver(center, &b, namedCallback, CFSTR("X18Test"), NULL, CFNotificationSuspensionBehaviorDeliverImmediately);
	CFNotificationCenterRemoveObserver(center, &a, NULL, NULL);
	CFNotificationCenterPostNotification(center, CFSTR("X18Test"), NULL, NULL, true);
	expect("RemoveObserver(A, NULL, NULL) removes A and leaves B", wildcardHits == 0 && namedHits == 1);
	CFNotificationCenterRemoveObserver(center, &b, NULL, NULL);
	// Posting with a sentinel is not a wildcard post: only observers that match the literal name/object get it.
	int c, objA, objB;
	wildcardHits = namedHits = 0;
	CFNotificationCenterAddObserver(center, &c, namedCallback, CFSTR("DarlingOtherName"), NULL, CFNotificationSuspensionBehaviorDeliverImmediately);
	CFNotificationCenterPostNotification(center, kCFNotificationAnyName, NULL, NULL, true);
	expect("a post named AnyName does not reach a differently named observer", namedHits == 0);
	CFNotificationCenterRemoveObserver(center, &c, NULL, NULL);
	CFNotificationCenterAddObserver(center, &c, namedCallback, CFSTR("DarlingOtherName"), &objA, CFNotificationSuspensionBehaviorDeliverImmediately);
	CFNotificationCenterPostNotification(center, CFSTR("DarlingOtherName"), kCFNotificationAnyObject, NULL, true);
	expect("a post with object AnyObject does not reach an observer of another object", namedHits == 0);
	CFNotificationCenterPostNotification(center, CFSTR("DarlingOtherName"), &objA, NULL, true);
	expect("the observer still gets its own object", namedHits == 1);
	CFNotificationCenterRemoveObserver(center, &c, NULL, NULL);
	(void)objB;
	return failures ? 1 : 0;
}

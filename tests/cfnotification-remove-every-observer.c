// CFNotificationCenterRemoveEveryObserver removes the registrations of one observer, not those of others.
#include <CoreFoundation/CoreFoundation.h>
#include <stdio.h>

static int first, second, third, failures;

static void count(CFNotificationCenterRef center, void *observer, CFStringRef name, const void *object, CFDictionaryRef info)
{
    ++*(observer != NULL ? (int *)observer : &third);
}

static void expectCounts(const char *what, int a, int b, int c)
{
    first = second = third = 0;
    CFNotificationCenterRef center = CFNotificationCenterGetLocalCenter();
    CFNotificationCenterPostNotification(center, CFSTR("org.darlinghq.test.one"), NULL, NULL, true);
    CFNotificationCenterPostNotification(center, CFSTR("org.darlinghq.test.two"), &failures, NULL, true);
    if (first != a || second != b || third != c)
    {
        printf("FAIL: %s: %d %d %d, expected %d %d %d\n", what, first, second, third, a, b, c);
        failures++;
    }
}

static void add(void *observer, CFStringRef name, const void *object)
{
    CFNotificationCenterAddObserver(CFNotificationCenterGetLocalCenter(), observer, count, name, object,
                                    CFNotificationSuspensionBehaviorDeliverImmediately);
}

int main(void)
{
    CFNotificationCenterRef center = CFNotificationCenterGetLocalCenter();
    add(&first, CFSTR("org.darlinghq.test.one"), NULL);
    add(&first, CFSTR("org.darlinghq.test.two"), &failures);
    add(&second, CFSTR("org.darlinghq.test.one"), NULL);
    add(NULL, CFSTR("org.darlinghq.test.two"), NULL);
    expectCounts("all registered", 2, 1, 1);
    CFNotificationCenterRemoveObserver(center, NULL, CFSTR("org.darlinghq.test.one"), NULL);
    expectCounts("NULL with another name removes nothing", 2, 1, 1);
    CFNotificationCenterRemoveObserver(center, NULL, CFSTR("org.darlinghq.test.two"), NULL);
    expectCounts("NULL is an observer like any other", 2, 1, 0);
    add(NULL, CFSTR("org.darlinghq.test.two"), NULL);
    CFNotificationCenterRemoveEveryObserver(center, NULL);
    expectCounts("NULL removes only the registrations with NULL", 2, 1, 0);
    add(NULL, CFSTR("org.darlinghq.test.two"), NULL);
    CFNotificationCenterRemoveEveryObserver(center, &failures);
    expectCounts("an unknown observer removes nothing", 2, 1, 1);
    CFNotificationCenterRemoveEveryObserver(center, &first);
    expectCounts("only the registrations of the first observer are gone", 0, 1, 1);
    CFNotificationCenterRemoveEveryObserver(center, &second);
    expectCounts("the second one is gone too", 0, 0, 1);
    for (int i = 0; i < 130; i++)
    {
        add(&first, CFSTR("org.darlinghq.test.one"), NULL);
    }
    add(&second, CFSTR("org.darlinghq.test.one"), NULL);
    expectCounts("many equal registrations", 130, 1, 1);
    CFNotificationCenterRemoveEveryObserver(center, &first);
    expectCounts("many equal registrations are all removed", 0, 1, 1);
    static char objects[129];
    for (int i = 0; i < 130; i++)
    {
        add(&first, CFSTR("org.darlinghq.test.two"), i < 129 ? (void *)&objects[i] : (void *)&failures);
    }
    expectCounts("many different registrations", 1, 1, 1);
    CFNotificationCenterRemoveEveryObserver(center, &first);
    expectCounts("many different registrations are all removed", 0, 1, 1);
    printf("%s\n", failures ? "FAILED" : "PASS");
    return failures != 0;
}

// CFLAGS: -fobjc-arc -framework Foundation
// The CFPreferences functions that take a container, imported by Calendar and Maps. The test also passes on macOS 26.7.3.
#import <Foundation/Foundation.h>

CFPropertyListRef _CFPreferencesCopyValueWithContainer(CFStringRef, CFStringRef, CFStringRef, CFStringRef, CFStringRef);
void _CFPreferencesSetValueWithContainer(CFStringRef, CFPropertyListRef, CFStringRef, CFStringRef, CFStringRef, CFStringRef);
Boolean _CFPreferencesSynchronizeWithContainer(CFStringRef, CFStringRef, CFStringRef, CFStringRef);
CFPropertyListRef _CFPreferencesCopyAppValueWithContainer(CFStringRef, CFStringRef, CFStringRef);
Boolean _CFPreferencesGetAppBooleanValueWithContainer(CFStringRef, CFStringRef, CFStringRef, Boolean *);
void _CFPreferencesSetAppValueWithContainer(CFStringRef, CFPropertyListRef, CFStringRef, CFStringRef);
void _CFXPreferencesRegisterDefaultValues(CFDictionaryRef);

#define USER kCFPreferencesCurrentUser
#define ANY kCFPreferencesAnyHost
#define HOST kCFPreferencesCurrentHost

static int failures;
#define CHECK(condition) do { if (!(condition)) { printf("FAIL line %d: %s\n", __LINE__, #condition); failures++; } } while (0)

static CFStringRef app = CFSTR("org.darlinghq.test.container");
static NSString *box; // the container

static id value(NSString *key, CFStringRef host, NSString *container)
{
	return CFBridgingRelease(_CFPreferencesCopyValueWithContainer((__bridge CFStringRef)key, app, USER, host, (__bridge CFStringRef)container));
}

static id appValue(NSString *key)
{
	return CFBridgingRelease(_CFPreferencesCopyAppValueWithContainer((__bridge CFStringRef)key, app, (__bridge CFStringRef)box));
}

static void set(NSString *key, id object, CFStringRef host, NSString *container)
{
	_CFPreferencesSetValueWithContainer((__bridge CFStringRef)key, (__bridge CFPropertyListRef)object, app, USER, host, (__bridge CFStringRef)container);
}

static NSDictionary *file(NSString *container, NSString *name)
{
	NSString *path = [container stringByAppendingPathComponent:[@"Library/Preferences" stringByAppendingPathComponent:name]];
	for (int i = 0; i < 50 && ![[NSFileManager defaultManager] fileExistsAtPath:path]; i++)
		usleep(100000); // the preferences daemon of macOS writes later
	return [NSDictionary dictionaryWithContentsOfFile:path];
}

static void testValues(void)
{
	set(@"a", @"one", ANY, box);
	CHECK([value(@"a", ANY, box) isEqual:@"one"] && value(@"a", HOST, box) == nil);
	CHECK(CFPreferencesCopyValue(CFSTR("a"), app, USER, ANY) == NULL);
	CHECK(_CFPreferencesSynchronizeWithContainer(app, USER, ANY, (__bridge CFStringRef)box));
	CHECK([file(box, @"org.darlinghq.test.container.plist") isEqual:@{@"a": @"one"}]);
	CHECK([value(@"a", ANY, [box stringByAppendingString:@"/"]) isEqual:@"one"]);

	set(@"a", @"host", HOST, box);
	CHECK([value(@"a", ANY, box) isEqual:@"one"] && [value(@"a", HOST, box) isEqual:@"host"]);
	CHECK([appValue(@"a") isEqual:@"host"]);
	set(@"a", nil, HOST, box);
	CHECK([appValue(@"a") isEqual:@"one"]);
	set(@"a", nil, ANY, box);
	CHECK(appValue(@"a") == nil);

	// a container that is not there yet, and none
	NSString *fresh = [box stringByAppendingPathComponent:@"not/there"];
	set(@"b", @"two", ANY, fresh);
	CHECK(_CFPreferencesSynchronizeWithContainer(app, USER, ANY, (__bridge CFStringRef)fresh));
	CHECK([file(fresh, @"org.darlinghq.test.container.plist") isEqual:@{@"b": @"two"}] && value(@"b", ANY, box) == nil);
	set(@"c", @"three", ANY, nil);
	CHECK([CFBridgingRelease(CFPreferencesCopyValue(CFSTR("c"), app, USER, ANY)) isEqual:@"three"] && [value(@"c", ANY, nil) isEqual:@"three"]);
	CHECK(value(@"c", ANY, box) == nil && appValue(@"c") == nil);
	set(@"c", nil, ANY, nil);
	CFPreferencesSynchronize(app, USER, ANY);
}

static void testApplicationValues(void)
{
	CFStringRef container = (__bridge CFStringRef)box;
	_CFPreferencesSetAppValueWithContainer(CFSTR("flag"), kCFBooleanTrue, app, container);
	CHECK([value(@"flag", ANY, box) isEqual:@YES] && value(@"flag", HOST, box) == nil && [appValue(@"flag") isEqual:@YES]);
	Boolean valid = 9;
	CHECK(_CFPreferencesGetAppBooleanValueWithContainer(CFSTR("flag"), app, container, &valid) && valid);
	CHECK(_CFPreferencesGetAppBooleanValueWithContainer(CFSTR("flag"), app, container, NULL));
	valid = 9;
	CHECK(!_CFPreferencesGetAppBooleanValueWithContainer(CFSTR("absent"), app, container, &valid) && !valid);
	_CFPreferencesSetAppValueWithContainer(CFSTR("flag"), CFSTR("text"), app, container);
	valid = 9;
	CHECK(!_CFPreferencesGetAppBooleanValueWithContainer(CFSTR("flag"), app, container, &valid) && !valid);
	_CFPreferencesSetAppValueWithContainer(CFSTR("flag"), NULL, app, container);
	CHECK(appValue(@"flag") == nil);
}

// The global values are those of the container, not those of the user.
static void testGlobalValues(void)
{
	NSString *directory = [box stringByAppendingPathComponent:@"globals/Library/Preferences"];
	[[NSFileManager defaultManager] createDirectoryAtPath:directory withIntermediateDirectories:YES attributes:nil error:NULL];
	[@{@"DarlingTestBoth": @"container"} writeToFile:[directory stringByAppendingPathComponent:@".GlobalPreferences.plist"] atomically:YES];
	box = [box stringByAppendingPathComponent:@"globals"];
	for (NSString *key in @[@"DarlingTestBoth", @"DarlingTestOutside"])
		CFPreferencesSetValue((__bridge CFStringRef)key, CFSTR("user"), kCFPreferencesAnyApplication, USER, ANY);
	CHECK([appValue(@"DarlingTestBoth") isEqual:@"container"] && appValue(@"DarlingTestOutside") == nil);
	for (NSString *key in @[@"DarlingTestBoth", @"DarlingTestOutside"])
		CFPreferencesSetValue((__bridge CFStringRef)key, NULL, kCFPreferencesAnyApplication, USER, ANY);
	CFPreferencesSynchronize(kCFPreferencesAnyApplication, USER, ANY);
}

// Then come the values for all users, which only root can write, and the registered defaults.
static void testSharedValues(void)
{
	_CFXPreferencesRegisterDefaultValues((__bridge CFDictionaryRef)@{@"DarlingTestRegistered": @"registered", @"DarlingTestMachine": @"registered"});
	CHECK([appValue(@"DarlingTestRegistered") isEqual:@"registered"]);
	set(@"DarlingTestRegistered", @"own", ANY, box);
	CHECK([appValue(@"DarlingTestRegistered") isEqual:@"own"]);

	CFPreferencesSetValue(CFSTR("DarlingTestMachine"), CFSTR("machine"), app, kCFPreferencesAnyUser, ANY);
	if (CFPreferencesSynchronize(app, kCFPreferencesAnyUser, ANY)) {
		CHECK([appValue(@"DarlingTestMachine") isEqual:@"machine"]);
		CFPreferencesSetValue(CFSTR("DarlingTestMachine"), NULL, app, kCFPreferencesAnyUser, ANY);
		CFPreferencesSynchronize(app, kCFPreferencesAnyUser, ANY);
	}

	// an empty container is none
	set(@"DarlingTestEmpty", @"plain", ANY, nil);
	CHECK([value(@"DarlingTestEmpty", ANY, @"") isEqual:@"plain"]);
	CHECK([CFBridgingRelease(_CFPreferencesCopyAppValueWithContainer(CFSTR("DarlingTestEmpty"), app, CFSTR(""))) isEqual:@"plain"]);
	set(@"DarlingTestEmpty", nil, ANY, nil);
	CFPreferencesSynchronize(app, USER, ANY);
}

int main(void)
{
	@autoreleasepool {
		box = [NSTemporaryDirectory() stringByAppendingPathComponent:[[NSUUID UUID] UUIDString]];
		NSString *root = box;
		[[NSFileManager defaultManager] createDirectoryAtPath:box withIntermediateDirectories:YES attributes:nil error:NULL];
		testValues();
		testApplicationValues();
		testGlobalValues();
		testSharedValues();
		[[NSFileManager defaultManager] removeItemAtPath:root error:NULL];
	}
	puts(failures ? "FAILED" : "PASS");
	return failures != 0;
}

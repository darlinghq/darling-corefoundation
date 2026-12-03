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
 * NSDateComponents dayOfYear, repeatedDay, isValidDate and isValidDateInCalendar: (public NSCalendar.h API).
 * Valid means the components survive a round trip through the calendar; a nil calendar gives NO;
 * dayOfYear and repeatedDay are stored, copied and (repeatedDay) archived.
 */
#import <Foundation/Foundation.h>

// declared here so the test also builds against headers that predate these properties
@interface NSDateComponents (ValidityTest)
@property NSInteger dayOfYear;
@property (getter=isRepeatedDay) BOOL repeatedDay;
@property (getter=isValidDate, readonly) BOOL validDate;
@end

static int failures;
#define CHECK(cond, ...) do { if (cond) printf("PASS "); else { printf("FAIL "); failures++; } printf(__VA_ARGS__); printf("\n"); } while (0)

static NSDateComponents *ymd(NSInteger y, NSInteger m, NSInteger d)
{
	NSDateComponents *c = [[[NSDateComponents alloc] init] autorelease];
	c.year = y; c.month = m; c.day = d;
	return c;
}

int main(void)
{
	@autoreleasepool {
		NSCalendar *greg = [[[NSCalendar alloc] initWithCalendarIdentifier:NSCalendarIdentifierGregorian] autorelease];
		[greg setTimeZone:[NSTimeZone timeZoneWithName:@"UTC"]];

		CHECK([ymd(2024, 2, 29) isValidDateInCalendar:greg], "29 February 2024 is valid");
		CHECK(![ymd(2023, 2, 29) isValidDateInCalendar:greg], "29 February 2023 is not valid");
		CHECK(![ymd(2024, 4, 31) isValidDateInCalendar:greg], "31 April is not valid");
		CHECK(![ymd(2024, 13, 1) isValidDateInCalendar:greg], "month 13 is not valid");
		CHECK([ymd(2024, 12, 31) isValidDateInCalendar:greg], "31 December is valid");

		NSDateComponents *time = ymd(2024, 5, 6);
		time.hour = 23; time.minute = 59; time.second = 59;
		CHECK([time isValidDateInCalendar:greg], "23:59:59 is valid");
		time.hour = 24;
		CHECK(![time isValidDateInCalendar:greg], "hour 24 is not valid");

		NSDateComponents *nano = ymd(2024, 5, 6);
		nano.hour = 12; nano.minute = 30; nano.second = 59; nano.nanosecond = 999999999;
		CHECK([nano isValidDateInCalendar:greg], "a valid date with nanosecond 999999999 is valid (no carry into the second)");
		nano.nanosecond = 123456789;
		CHECK([nano isValidDateInCalendar:greg], "a valid date with a nanosecond that a double cannot hold is valid");
		nano.nanosecond = 1000000000;
		CHECK(![nano isValidDateInCalendar:greg], "nanosecond 10^9 is not valid");
		nano.nanosecond = -1;
		CHECK(![nano isValidDateInCalendar:greg], "a negative nanosecond is not valid");
		// QUIRK (inference, see NSDateComponents.m): no component set is valid
		CHECK([[[[NSDateComponents alloc] init] autorelease] isValidDateInCalendar:greg], "empty components are valid (QUIRK, inference)");
		NSDateComponents *zoned = ymd(2024, 5, 6);
		zoned.hour = 23; zoned.minute = 30;
		zoned.timeZone = [NSTimeZone timeZoneWithName:@"Pacific/Auckland"];
		CHECK([zoned isValidDateInCalendar:greg], "a valid date with a receiver time zone is valid in that time zone");
		zoned.month = 4; zoned.day = 31;
		CHECK(![zoned isValidDateInCalendar:greg], "31 April is not valid with a receiver time zone");
		CHECK(![ymd(2024, 2, 29) isValidDateInCalendar:nil], "a nil calendar gives NO");
		NSDateComponents *noCal = ymd(2024, 2, 29);
		CHECK(!noCal.validDate, "isValidDate is NO without a calendar");
		noCal.calendar = greg;
		CHECK(noCal.validDate, "isValidDate is YES for a valid date with the calendar set");
		NSDateComponents *bad = ymd(2023, 2, 30);
		bad.calendar = greg;
		CHECK(!bad.validDate, "isValidDate is NO for 30 February 2023");

		NSDateComponents *c = [[[NSDateComponents alloc] init] autorelease];
		CHECK(c.dayOfYear == NSDateComponentUndefined, "dayOfYear is undefined when unset");
		CHECK(!c.repeatedDay, "repeatedDay is NO when unset");
		c.dayOfYear = 200; c.repeatedDay = YES;
		CHECK(c.dayOfYear == 200 && c.repeatedDay, "dayOfYear and repeatedDay read back");
		NSDateComponents *copy = [[c copy] autorelease];
		CHECK(copy.dayOfYear == 200 && copy.repeatedDay, "a copy keeps dayOfYear and repeatedDay");
		CHECK([c valueForComponent:(NSCalendarUnit)(1 << 16)] == 200, "valueForComponent: reads the day of year unit");
		NSData *archive = [NSKeyedArchiver archivedDataWithRootObject:c requiringSecureCoding:YES error:NULL];
		NSDateComponents *back = [NSKeyedUnarchiver unarchivedObjectOfClass:[NSDateComponents class] fromData:archive error:NULL];
		CHECK(back != nil && back.repeatedDay, "repeatedDay survives archiving");
	}
	printf("%s\n", failures ? "FAILED" : "PASS: NSDateComponents validity");
	return failures != 0;
}

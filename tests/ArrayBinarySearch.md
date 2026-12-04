# NSArray and NSOrderedSet binary search

Build ArrayBinarySearch.m against Foundation and run it under Darling (or on macOS).

`-indexOfObject:inSortedRange:options:usingComparator:` of NSArray and NSOrderedSet is compared with a linear scan for the First, Last and InsertionIndex options, on distinct and equal objects, whole and partial ranges and an empty range, plus the exceptions (range beyond the end, First and Last together) and the empty array. The expected values are those of macOS 26.7.3 and 10.14.4.

Before the change the ordered set did not terminate for values outside the array and returned wrong indexes for others, and the array answered wrongly for Last and for ranges that do not start at 0 when objects compare equal; after it all checks pass.

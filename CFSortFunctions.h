#ifndef CF_SORT_FUNCTIONS_H
#define CF_SORT_FUNCTIONS_H

#if __BLOCKS__
void CFSortIndexes(CFIndex *indexBuffer, CFIndex count, CFOptionFlags opts, CFComparisonResult (^cmp)(CFIndex, CFIndex));
#else
// The same sort for the callers that cannot form a Block: the comparison is a function and a context
CF_PRIVATE void _CFSortIndexesWithFunction(CFIndex *indexBuffer, CFIndex count, CFOptionFlags opts, CFComparisonResult (*function)(CFIndex, CFIndex, void *), void *context);
#endif /* __BLOCKS__ */

#endif // CF_SORT_FUNCTIONS_H
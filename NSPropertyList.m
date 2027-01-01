//
//  NSPropertyList.m
//  CoreFoundation
//
//  Copyright (c) 2014 Apportable. All rights reserved.
//

#import <Foundation/NSPropertyList.h>
#import <Foundation/NSData.h>
#import <Foundation/NSString.h>

@implementation NSPropertyListSerialization

static void _assignAutoreleasedCFError(NSError **outError, CFErrorRef cfError)
{
    if (cfError == NULL)
    {
        return;
    }
    if (outError != NULL)
    {
        *outError = [(NSError *)cfError autorelease];
    }
    else
    {
        CFRelease(cfError);
    }
}

+ (BOOL)propertyList:(id)plist isValidForFormat:(NSPropertyListFormat)format
{
    return CFPropertyListIsValid((CFPropertyListRef)plist, (CFPropertyListFormat)format);
}

+ (NSData *)dataWithPropertyList:(id)plist format:(NSPropertyListFormat)format options:(NSPropertyListWriteOptions)opt error:(out NSError **)error
{
    CFErrorRef cfError = NULL;
    NSData *data = (NSData *)CFPropertyListCreateData(kCFAllocatorDefault, (CFPropertyListRef)plist, (CFPropertyListFormat)format, opt, error != NULL ? &cfError : NULL);
    _assignAutoreleasedCFError(error, cfError);
    return [data autorelease];
}

+ (NSInteger)writePropertyList:(id)plist toStream:(NSOutputStream *)stream format:(NSPropertyListFormat)format options:(NSPropertyListWriteOptions)opt error:(out NSError **)error
{
    CFErrorRef cfError = NULL;
    NSInteger written = CFPropertyListWrite((CFPropertyListRef)plist, (CFWriteStreamRef)stream, (CFPropertyListFormat)format, opt, error != NULL ? &cfError : NULL);
    _assignAutoreleasedCFError(error, cfError);
    return written;
}

+ (id)propertyListWithData:(NSData *)data options:(NSPropertyListReadOptions)opt format:(NSPropertyListFormat *)format error:(out NSError **)error
{
    CFErrorRef cfError = NULL;
    id plist = (id)CFPropertyListCreateWithData(kCFAllocatorDefault, (CFDataRef)data, opt, (CFPropertyListFormat *)format, error != NULL ? &cfError : NULL);
    _assignAutoreleasedCFError(error, cfError);
    return [plist autorelease];
}

+ (id)propertyListWithStream:(NSInputStream *)stream options:(NSPropertyListReadOptions)opt format:(NSPropertyListFormat *)format error:(out NSError **)error
{
    CFErrorRef cfError = NULL;
    id plist = (id)CFPropertyListCreateWithStream(kCFAllocatorDefault, (CFReadStreamRef)stream, 0, opt, (CFPropertyListFormat *)format, error != NULL ? &cfError : NULL);
    _assignAutoreleasedCFError(error, cfError);
    return [plist autorelease];
}

+ (NSData *)dataFromPropertyList:(id)plist format:(NSPropertyListFormat)format errorDescription:(out __strong NSString **)errorString
{
    if (errorString != NULL)
    {
        *errorString = nil;
    }
    CFWriteStreamRef stream = CFWriteStreamCreateWithAllocatedBuffers(kCFAllocatorDefault, kCFAllocatorDefault);
    if (stream == NULL || !CFWriteStreamOpen(stream))
    {
        if (stream != NULL)
        {
            CFRelease(stream);
        }
        if (errorString != NULL)
        {
            *errorString = (NSString *)CFRetain(CFSTR("Property list writing could not be completed because the output stream could not be opened."));
        }
        return nil;
    }

    CFIndex written = CFPropertyListWriteToStream((CFPropertyListRef)plist, stream, (CFPropertyListFormat)format, (CFStringRef *)errorString);
    NSData *data = nil;
    if (written > 0)
    {
        data = (NSData *)CFWriteStreamCopyProperty(stream, kCFStreamPropertyDataWritten);
    }
    CFWriteStreamClose(stream);
    CFRelease(stream);

    return [data autorelease];
}

+ (id)propertyListFromData:(NSData *)data mutabilityOption:(NSPropertyListMutabilityOptions)opt format:(NSPropertyListFormat *)format errorDescription:(out __strong NSString **)errorString
{
    if (errorString != NULL)
    {
        *errorString = nil;
    }
    CFErrorRef error = NULL;
    id plist = (id)CFPropertyListCreateWithData(kCFAllocatorDefault, (CFDataRef)data, opt, (CFPropertyListFormat *)format, errorString != NULL ? &error : NULL);
    
    if (plist == nil && errorString != NULL)
    {
        if (error == NULL)
        {
            *errorString = (NSString *)CFRetain(CFSTR("Internal error, could not procure error to display"));
        }
        else
        {
            *errorString = (NSString *)CFErrorCopyDescription(error);
        }
    }
    if (error != NULL)
    {
        CFRelease(error);
    }
    
    return [plist autorelease];
}

@end

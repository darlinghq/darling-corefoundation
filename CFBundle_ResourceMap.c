// SPDX-License-Identifier: MPL-2.0
// Copyright (C) 2026 Lubos Dolezel

#include <CoreFoundation/CFBundlePriv.h>
#include "CFInternal.h"
#include <pthread.h>

#if DEPLOYMENT_TARGET_MACOSX
CF_PRIVATE void *__CFLookupCarbonCoreFunction(const char *name);
#endif

static const _CFBundleResourceMapProvider *resourceManager;
static pthread_once_t resourceManagerOnce = PTHREAD_ONCE_INIT;

static void loadResourceManager(void) {
#if DEPLOYMENT_TARGET_MACOSX
    const _CFBundleResourceMapProvider *(*getProvider)(void) =
        __CFLookupCarbonCoreFunction("_DarlingCarbonCoreBundleResourceMapProvider");
    if (getProvider)
        resourceManager = getProvider();
#endif
}

CFBundleRefNum CFBundleOpenBundleResourceMap(CFBundleRef bundle) {
    if (!bundle)
        return -1;
    pthread_once(&resourceManagerOnce, loadResourceManager);
    return resourceManager ? resourceManager->openMap(bundle) : -1;
}

SInt32 CFBundleOpenBundleResourceFiles(CFBundleRef bundle, CFBundleRefNum *refNum, CFBundleRefNum *localizedRefNum) {
    if (refNum)
        *refNum = -1;
    if (localizedRefNum)
        *localizedRefNum = -1;
    if (!bundle)
        return -193;
    pthread_once(&resourceManagerOnce, loadResourceManager);
    return resourceManager ? resourceManager->openFiles(bundle, refNum, localizedRefNum) : -193;
}

void CFBundleCloseBundleResourceMap(CFBundleRef bundle, CFBundleRefNum refNum) {
    if (!bundle || refNum <= 0)
        return;
    pthread_once(&resourceManagerOnce, loadResourceManager);
    if (resourceManager)
        resourceManager->closeMap(refNum);
}

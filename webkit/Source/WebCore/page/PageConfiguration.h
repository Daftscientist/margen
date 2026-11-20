/*
 * Copyright (C) 2014-2025 Apple Inc. All rights reserved.
 *
 * Redistribution and use in source and binary forms, with or without
 * modification, are permitted provided that the following conditions
 * are met:
 * 1. Redistributions of source code must retain the above copyright
 *    notice, this list of conditions and the following disclaimer.
 * 2. Redistributions in binary form must reproduce the above copyright
 *    notice, this list of conditions and the following disclaimer in the
 *    documentation and/or other materials provided with the distribution.
 *
 * THIS SOFTWARE IS PROVIDED BY APPLE COMPUTER, INC. ``AS IS'' AND ANY
 * EXPRESS OR IMPLIED WARRANTIES, INCLUDING, BUT NOT LIMITED TO, THE
 * IMPLIED WARRANTIES OF MERCHANTABILITY AND FITNESS FOR A PARTICULAR
 * PURPOSE ARE DISCLAIMED.  IN NO EVENT SHALL APPLE COMPUTER, INC. OR
 * CONTRIBUTORS BE LIABLE FOR ANY DIRECT, INDIRECT, INCIDENTAL, SPECIAL,
 * EXEMPLARY, OR CONSEQUENTIAL DAMAGES (INCLUDING, BUT NOT LIMITED TO,
 * PROCUREMENT OF SUBSTITUTE GOODS OR SERVICES; LOSS OF USE, DATA, OR
 * PROFITS; OR BUSINESS INTERRUPTION) HOWEVER CAUSED AND ON ANY THEORY
 * OF LIABILITY, WHETHER IN CONTRACT, STRICT LIABILITY, OR TORT
 * (INCLUDING NEGLIGENCE OR OTHERWISE) ARISING IN ANY WAY OUT OF THE USE
 * OF THIS SOFTWARE, EVEN IF ADVISED OF THE POSSIBILITY OF SUCH DAMAGE.
 */

#pragma once

#include <WebCore/BrowsingContextGroupIdentifier.h>
#include <WebCore/ContentSecurityPolicy.h>
#include <WebCore/FrameIdentifier.h>
#include <WebCore/PageIdentifier.h>
#include <WebCore/ReferrerPolicy.h>
#include <WebCore/ShouldRelaxThirdPartyCookieBlocking.h>
#include <pal/SessionID.h>
#include <wtf/CompletionHandler.h>
#include <wtf/Forward.h>
#include <wtf/HashSet.h>
#include <wtf/Noncopyable.h>
#include <wtf/Platform.h>
#include <wtf/RefPtr.h>
#include <wtf/RobinHoodHashSet.h>
#include <wtf/TZoneMalloc.h>
#include <wtf/UniqueRef.h>
#include <wtf/Vector.h>

#if PLATFORM(IOS_FAMILY) && ENABLE(DEVICE_ORIENTATION)
#include <WebCore/DeviceOrientationUpdateProvider.h>
#endif

#if ENABLE(IMAGE_ANALYSIS)
#include <WebCore/ImageAnalysisQueue.h>
#endif

namespace WebCore {

class AlternativeTextClient;
class AttachmentElementClient;
class BackForwardClient;
class ChromeClient;
class ContextMenuClient;
class CookieJar;
class DiagnosticLoggingClient;
class DragClient;
class EditorClient;
class Frame;
class FrameLoader;
class HistoryItemClient;
class LocalFrameLoaderClient;
class PaymentCoordinatorClient;
class PerformanceLoggingClient;
class DocumentSyncClient;
class ProgressTrackerClient;
class RemoteFrame;
class RemoteFrameClient;
class UserContentURLPattern;
class ValidationMessageClient;
class VisitedLinkStore;

enum class SandboxFlag : uint16_t;
using SandboxFlags = OptionSet<SandboxFlag>;

class PageConfiguration {
    WTF_MAKE_TZONE_ALLOCATED_EXPORT(PageConfiguration, WEBCORE_EXPORT);
    WTF_MAKE_NONCOPYABLE(PageConfiguration);
public:

    struct LocalMainFrameCreationParameters {
        CompletionHandler<UniqueRef<LocalFrameLoaderClient>(LocalFrame&, FrameLoader&)> clientCreator;
        SandboxFlags effectiveSandboxFlags;
        ReferrerPolicy effectiveReferrerPolicy { ReferrerPolicy::EmptyString };
    };
    using MainFrameCreationParameters = Variant<LocalMainFrameCreationParameters, CompletionHandler<UniqueRef<RemoteFrameClient>(RemoteFrame&)>>;

    WEBCORE_EXPORT PageConfiguration(
        std::optional<PageIdentifier>,
        std::optional<BrowsingContextGroupIdentifier>,
        PAL::SessionID,
        UniqueRef<EditorClient>&&,
        Ref<BackForwardClient>&&,
        Ref<CookieJar>&&,
        UniqueRef<ProgressTrackerClient>&&,
        MainFrameCreationParameters&&,
        FrameIdentifier mainFrameIdentifier,
        RefPtr<Frame>&& mainFrameOpener,
        Ref<HistoryItemClient>&&,
#if ENABLE(CONTEXT_MENUS)
        UniqueRef<ContextMenuClient>&&,
#endif
#if ENABLE(APPLE_PAY)
        Ref<PaymentCoordinatorClient>&&,
#endif
        UniqueRef<ChromeClient>&&,
        UniqueRef<DocumentSyncClient>&&
    );
    WEBCORE_EXPORT ~PageConfiguration();
    PageConfiguration(PageConfiguration&&);

    std::optional<PageIdentifier> identifier;
    std::optional<BrowsingContextGroupIdentifier> browsingContextGroupIdentifier;
    PAL::SessionID sessionID;
    std::unique_ptr<AlternativeTextClient> alternativeTextClient;
    UniqueRef<ChromeClient> chromeClient;
#if ENABLE(CONTEXT_MENUS)
    UniqueRef<ContextMenuClient> contextMenuClient;
#endif
    UniqueRef<EditorClient> editorClient;
    std::unique_ptr<DragClient> dragClient;
#if ENABLE(APPLE_PAY)
    Ref<PaymentCoordinatorClient> paymentCoordinatorClient;
#endif

    UniqueRef<ProgressTrackerClient> progressTrackerClient;
    Ref<BackForwardClient> backForwardClient;
    Ref<CookieJar> cookieJar;
    std::unique_ptr<ValidationMessageClient> validationMessageClient;

    MainFrameCreationParameters mainFrameCreationParameters;

    FrameIdentifier mainFrameIdentifier;
    RefPtr<Frame> mainFrameOpener;
    std::unique_ptr<DiagnosticLoggingClient> diagnosticLoggingClient;
    std::unique_ptr<PerformanceLoggingClient> performanceLoggingClient;

    RefPtr<VisitedLinkStore> visitedLinkStore;

#if ENABLE(DEVICE_ORIENTATION) && PLATFORM(IOS_FAMILY)
    RefPtr<DeviceOrientationUpdateProvider> deviceOrientationUpdateProvider;
#endif
    Vector<UserContentURLPattern> corsDisablingPatterns;
    HashSet<String> maskedURLSchemes;

    // FIXME: These should be all be Settings.
    bool loadsSubresources { true };
    std::optional<MemoryCompactLookupOnlyRobinHoodHashSet<String>> allowedNetworkHosts;
    ShouldRelaxThirdPartyCookieBlocking shouldRelaxThirdPartyCookieBlocking { ShouldRelaxThirdPartyCookieBlocking::No };
    bool httpsUpgradeEnabled { true };
    std::optional<std::pair<uint16_t, uint16_t>> portsForUpgradingInsecureSchemeForTesting;

#if PLATFORM(IOS_FAMILY)
    bool canShowWhileLocked { false };
#endif

#if ENABLE(ATTACHMENT_ELEMENT)
    std::unique_ptr<AttachmentElementClient> attachmentElementClient;
#endif

    Ref<HistoryItemClient> historyItemClient;

    ContentSecurityPolicyModeForExtension contentSecurityPolicyModeForExtension { WebCore::ContentSecurityPolicyModeForExtension::None };

    UniqueRef<DocumentSyncClient> documentSyncClient;

#if HAVE(AUDIT_TOKEN)
    std::optional<audit_token_t> presentingApplicationAuditToken;
#endif

#if PLATFORM(COCOA)
    String presentingApplicationBundleIdentifier;
#endif

#if ENABLE(IMAGE_ANALYSIS)
    std::optional<ImageTranslationLanguageIdentifiers> imageTranslationLanguageIdentifiers;
#endif
};

}

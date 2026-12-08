// SPDX-License-Identifier: LGPL-2.1-or-later
// Copyright (c) 2026 Margen contributors
#include "config.h"
#include "AXNotificationSink.h"
#include "QualifiedName.h"
#include "HTMLNames.h"
#include "NodeName.h"
#include <atomic>
namespace WebCore {
static std::atomic<bool> accessibilityIsEnabled { false };
bool AXNotificationSink::accessibilityEnabled() { return accessibilityIsEnabled.load(std::memory_order_relaxed); }
void AXNotificationSink::setAccessibilityEnabled(bool enabled) { accessibilityIsEnabled.store(enabled, std::memory_order_relaxed); }
static std::atomic<bool> accessibilityEnhancedUserInterfaceIsEnabled { false };
static std::atomic<bool> isolatedTreeIsEnabled { false };
static std::atomic<bool> spellCheckingIsAllowed { true };
bool AXNotificationSink::accessibilityEnhancedUserInterfaceEnabled() { return accessibilityEnhancedUserInterfaceIsEnabled.load(std::memory_order_relaxed); }
void AXNotificationSink::setAccessibilityEnhancedUserInterfaceEnabled(bool enabled) { accessibilityEnhancedUserInterfaceIsEnabled.store(enabled, std::memory_order_relaxed); }
bool AXNotificationSink::isIsolatedTreeEnabled() { return isolatedTreeIsEnabled.load(std::memory_order_relaxed); }
void AXNotificationSink::setIsolatedTreeEnabled(bool enabled) { isolatedTreeIsEnabled.store(enabled, std::memory_order_relaxed); }
bool AXNotificationSink::shouldSpellCheck() { return spellCheckingIsAllowed.load(std::memory_order_relaxed); }
void AXNotificationSink::setShouldSpellCheck(bool allowed) { spellCheckingIsAllowed.store(allowed, std::memory_order_relaxed); }
bool AXNotificationSink::isRelationAttribute(const QualifiedName& attribute)
{
    // A faster equivalent of relationAttributes().contains(attribute) for the DOM-mutation hot
    // path (Element::attributeChanged). Keep this in sync with the list in relationAttributes().
    switch (attribute.nodeName()) {
    case AttributeNames::aria_actionsAttr:
    case AttributeNames::aria_activedescendantAttr:
    case AttributeNames::aria_controlsAttr:
    case AttributeNames::aria_describedbyAttr:
    case AttributeNames::aria_detailsAttr:
    case AttributeNames::aria_errormessageAttr:
    case AttributeNames::aria_flowtoAttr:
    case AttributeNames::aria_labelledbyAttr:
    case AttributeNames::aria_labeledbyAttr:
    case AttributeNames::aria_ownsAttr:
    case AttributeNames::commandforAttr:
    case AttributeNames::headersAttr:
    case AttributeNames::popovertargetAttr:
        return true;
    default:
        return false;
    }
}
}

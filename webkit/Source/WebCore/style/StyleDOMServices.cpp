// SPDX-License-Identifier: LGPL-2.1-or-later
// Copyright (c) 2026 Margen contributors

#include "config.h"
#include "StyleDOMServices.h"

#include "CSSFontSelector.h"
#include "DOMLayerRegistry.h"
#include "Document.h"
#include "ShadowRoot.h"
#include "StyleComputedStyle+GettersInlines.h"
#include "StyleDOMInvalidationClient.h"
#include "StyleDocumentScope.h"
#include "StyleScope.h"
#include "StyleScopeInvalidationServices.h"
#include <wtf/NeverDestroyed.h>
#include <wtf/TZoneMallocInlines.h>

namespace WebCore {

WTF_MAKE_TZONE_ALLOCATED_IMPL(StyleDocumentExtension);

StyleDOMServices& StyleDOMServices::singleton()
{
    static NeverDestroyed<StyleDOMServices> services;
    return services;
}

void StyleDOMServices::setUpdateDriverProvider(UpdateDriverProvider provider)
{
    ASSERT(provider);
    ASSERT(!m_updateDriverProvider || m_updateDriverProvider == provider);
    m_updateDriverProvider = provider;
}

void StyleDOMServices::setScopeInvalidationServicesFactory(ScopeInvalidationServicesFactory factory)
{
    RELEASE_ASSERT(factory);
    RELEASE_ASSERT(!m_scopeInvalidationServicesFactory || m_scopeInvalidationServicesFactory == factory);
    m_scopeInvalidationServicesFactory = factory;
}

std::unique_ptr<Style::StyleScopeInvalidationServices> StyleDOMServices::createScopeInvalidationServices(Document& document) const
{
    // Never silently substitute detached facts for an integrated document.
    RELEASE_ASSERT(m_scopeInvalidationServicesFactory);
    return m_scopeInvalidationServicesFactory(document);
}

std::unique_ptr<DocumentExtension> StyleDOMServices::createDocumentExtension(Document&)
{
    return makeUnique<StyleDocumentExtension>();
}

// As ShadowRoot creates its scope today.
std::unique_ptr<TreeScopeStyleSheets> StyleDOMServices::createShadowRootStyleSheets(ShadowRoot& shadowRoot)
{
    return makeUnique<Style::Scope>(shadowRoot);
}

TreeScopeStyleSheets& StyleDOMServices::documentStyleSheets(Document& document)
{
    return document.styleScope();
}

DocumentStyleSheets& StyleDOMServices::documentStyleSheetSet(Document& document)
{
    return document.styleScope();
}

StyleInvalidationClient& StyleDOMServices::invalidation()
{
    return StyleDOMInvalidationClient::singleton();
}

const ComputedStyleFacts& StyleDOMServices::facts() const
{
    return *this;
}

// ComputedStyleHandle's deleter: the handle owns the style as std::unique_ptr<Style::ComputedStyle> does today.
void StyleDOMServices::destroyComputedStyle(Style::ComputedStyle* style)
{
    std::default_delete<Style::ComputedStyle>()(style);
}

// As Document::fontSelector() creates it today.
RefPtr<FontSelector> StyleDOMServices::createFontSelector(Document& document)
{
    return CSSFontSelector::create(document);
}

DocumentUpdateDriver& StyleDOMServices::updateDriver(Document& document)
{
    // The compose component registers the provider (D1, O5); before that no DOM caller asks for the driver.
    RELEASE_ASSERT(m_updateDriverProvider);
    return m_updateDriverProvider(document);
}

// ComputedStyleFacts: each fact is the getter (and comparison) the DOM caller uses today.

Style::Display StyleDOMServices::display(const Style::ComputedStyle& style) const
{
    return style.display();
}

bool StyleDOMServices::isVisibilityVisible(const Style::ComputedStyle& style) const
{
    return style.visibility() == Visibility::Visible;
}

bool StyleDOMServices::isUsedVisibilityVisible(const Style::ComputedStyle& style) const
{
    return style.usedVisibility() == Visibility::Visible;
}

bool StyleDOMServices::effectiveInert(const Style::ComputedStyle& style) const
{
    return style.effectiveInert();
}

bool StyleDOMServices::isOpacityTransparent(const Style::ComputedStyle& style) const
{
    return style.opacity().isTransparent();
}

bool StyleDOMServices::isContentVisibilityVisible(const Style::ComputedStyle& style) const
{
    return style.contentVisibility() == ContentVisibility::Visible;
}

bool StyleDOMServices::isContentVisibilityAuto(const Style::ComputedStyle& style) const
{
    return style.contentVisibility() == ContentVisibility::Auto;
}

bool StyleDOMServices::isUsedContentVisibilityHidden(const Style::ComputedStyle& style) const
{
    return style.usedContentVisibility() == ContentVisibility::Hidden;
}

bool StyleDOMServices::isUsedContentVisibilityAuto(const Style::ComputedStyle& style) const
{
    return style.usedContentVisibility() == ContentVisibility::Auto;
}

bool StyleDOMServices::autoRevealsWhenFound(const Style::ComputedStyle& style) const
{
    return style.autoRevealsWhenFound();
}

bool StyleDOMServices::hasSizeContainment(const Style::ComputedStyle& style) const
{
    return style.containerType().hasSizeContainment();
}

bool StyleDOMServices::hasUsedAppearance(const Style::ComputedStyle& style) const
{
    return style.hasUsedAppearance();
}

StyleAppearance StyleDOMServices::usedAppearance(const Style::ComputedStyle& style) const
{
    return style.usedAppearance();
}

WritingMode StyleDOMServices::writingMode(const Style::ComputedStyle& style) const
{
    return style.writingMode();
}

UnicodeBidi StyleDOMServices::unicodeBidi(const Style::ComputedStyle& style) const
{
    return style.unicodeBidi();
}

bool StyleDOMServices::isUsedUserModifyReadOnly(const Style::ComputedStyle& style) const
{
    return style.usedUserModify() == UserModify::ReadOnly;
}

bool StyleDOMServices::isUsedUserModifyReadWrite(const Style::ComputedStyle& style) const
{
    return style.usedUserModify() == UserModify::ReadWrite;
}

bool StyleDOMServices::isUsedUserModifyReadWritePlaintextOnly(const Style::ComputedStyle& style) const
{
    return style.usedUserModify() == UserModify::ReadWritePlaintextOnly;
}

bool StyleDOMServices::isUsedUserSelectAll(const Style::ComputedStyle& style) const
{
    return style.usedUserSelect() == UserSelect::All;
}

bool StyleDOMServices::isUsedUserSelectNone(const Style::ComputedStyle& style) const
{
    return style.usedUserSelect() == UserSelect::None;
}

bool StyleDOMServices::isUserDragElement(const Style::ComputedStyle& style) const
{
    return style.userDrag() == UserDrag::Element;
}

bool StyleDOMServices::isTouchActionAuto(const Style::ComputedStyle& style) const
{
    return style.touchAction().isAuto();
}

bool StyleDOMServices::isTextCombineNone(const Style::ComputedStyle& style) const
{
    return style.textCombine() == TextCombine::None;
}

bool StyleDOMServices::isTextOverflowEllipsis(const Style::ComputedStyle& style) const
{
    return style.textOverflow() == TextOverflow::Ellipsis;
}

bool StyleDOMServices::isCursorTypePointer(const Style::ComputedStyle& style) const
{
    return style.cursorType() == CursorType::Pointer;
}

bool StyleDOMServices::isPositionFixed(const Style::ComputedStyle& style) const
{
    return style.position() == PositionType::Fixed;
}

bool StyleDOMServices::usesViewportUnits(const Style::ComputedStyle& style) const
{
    return style.usesViewportUnits();
}

bool StyleDOMServices::isOverflowVisible(const Style::ComputedStyle& style) const
{
    return style.isOverflowVisible();
}

bool StyleDOMServices::isWidthAuto(const Style::ComputedStyle& style) const
{
    return style.width().isAuto();
}

bool StyleDOMServices::isWidthPercent(const Style::ComputedStyle& style) const
{
    return style.width().isPercent();
}

const FontCascade& StyleDOMServices::fontCascade(const Style::ComputedStyle& style) const
{
    return style.fontCascade();
}

Color StyleDOMServices::visitedDependentColorApplyingColorFilter(const Style::ComputedStyle& style) const
{
    return style.visitedDependentColorApplyingColorFilter();
}

Color StyleDOMServices::visitedDependentBackgroundColorApplyingColorFilter(const Style::ComputedStyle& style) const
{
    return style.visitedDependentBackgroundColorApplyingColorFilter();
}

// G3 D1/O6: the style layer registers itself with the DOM (registerEngineDOMLayers(), crate shims).
void registerStyleLayer()
{
    DOMLayerRegistry::registerStyleLayer(StyleDOMServices::singleton());
}

} // namespace WebCore

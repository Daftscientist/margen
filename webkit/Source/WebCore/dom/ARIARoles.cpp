// SPDX-License-Identifier: LGPL-2.1-or-later
// Copyright (c) 2026 Margen contributors
#include "config.h"
#include "ARIARoles.h"

#include "AccessibilityRole.h"
#include <wtf/ASCIICType.h>
#include <wtf/HashMap.h>
#include <wtf/text/StringHash.h>
#include <wtf/text/StringView.h>

namespace WebCore {
namespace ARIARoles {

using ARIARoleMap = HashMap<String, AccessibilityRole, ASCIICaseInsensitiveHash>;

static ARIARoleMap* gAriaRoleMap = nullptr;
static ReverseRoleMap* gAriaReverseRoleMap = nullptr;

struct RoleEntry {
    String ariaRole;
    AccessibilityRole webcoreRole;
};

static void initializeAriaRoleMap()
{
    if (gAriaRoleMap)
        return;
    ASSERT(!gAriaReverseRoleMap);

    const std::array roles {
        RoleEntry { "alert"_s, AccessibilityRole::ApplicationAlert },
        RoleEntry { "alertdialog"_s, AccessibilityRole::ApplicationAlertDialog },
        RoleEntry { "application"_s, AccessibilityRole::WebApplication },
        RoleEntry { "article"_s, AccessibilityRole::DocumentArticle },
        RoleEntry { "banner"_s, AccessibilityRole::LandmarkBanner },
        RoleEntry { "blockquote"_s, AccessibilityRole::Blockquote },
        RoleEntry { "button"_s, AccessibilityRole::Button },
        RoleEntry { "caption"_s, AccessibilityRole::Caption },
        RoleEntry { "code"_s, AccessibilityRole::Code },
        RoleEntry { "checkbox"_s, AccessibilityRole::Checkbox },
        RoleEntry { "complementary"_s, AccessibilityRole::LandmarkComplementary },
        RoleEntry { "contentinfo"_s, AccessibilityRole::LandmarkContentInfo },
        RoleEntry { "deletion"_s, AccessibilityRole::Deletion },
        RoleEntry { "dialog"_s, AccessibilityRole::ApplicationDialog },
        RoleEntry { "directory"_s, AccessibilityRole::Directory },
        // The 'doc-*' roles are defined the ARIA DPUB mobile: https://www.w3.org/TR/dpub-aam-1.0
        // Editor's draft is currently at https://w3c.github.io/dpub-aam
        RoleEntry { "doc-abstract"_s, AccessibilityRole::TextGroup },
        RoleEntry { "doc-acknowledgments"_s, AccessibilityRole::LandmarkDocRegion },
        RoleEntry { "doc-afterword"_s, AccessibilityRole::LandmarkDocRegion },
        RoleEntry { "doc-appendix"_s, AccessibilityRole::LandmarkDocRegion },
        RoleEntry { "doc-backlink"_s, AccessibilityRole::Link },
        RoleEntry { "doc-biblioentry"_s, AccessibilityRole::ListItem },
        RoleEntry { "doc-bibliography"_s, AccessibilityRole::LandmarkDocRegion },
        RoleEntry { "doc-biblioref"_s, AccessibilityRole::Link },
        RoleEntry { "doc-chapter"_s, AccessibilityRole::LandmarkDocRegion },
        RoleEntry { "doc-colophon"_s, AccessibilityRole::TextGroup },
        RoleEntry { "doc-conclusion"_s, AccessibilityRole::LandmarkDocRegion },
        RoleEntry { "doc-cover"_s, AccessibilityRole::Image },
        RoleEntry { "doc-credit"_s, AccessibilityRole::TextGroup },
        RoleEntry { "doc-credits"_s, AccessibilityRole::LandmarkDocRegion },
        RoleEntry { "doc-dedication"_s, AccessibilityRole::TextGroup },
        RoleEntry { "doc-endnote"_s, AccessibilityRole::ListItem },
        RoleEntry { "doc-endnotes"_s, AccessibilityRole::LandmarkDocRegion },
        RoleEntry { "doc-epigraph"_s, AccessibilityRole::TextGroup },
        RoleEntry { "doc-epilogue"_s, AccessibilityRole::LandmarkDocRegion },
        RoleEntry { "doc-errata"_s, AccessibilityRole::LandmarkDocRegion },
        RoleEntry { "doc-example"_s, AccessibilityRole::TextGroup },
        RoleEntry { "doc-footnote"_s, AccessibilityRole::Footnote },
        RoleEntry { "doc-foreword"_s, AccessibilityRole::LandmarkDocRegion },
        RoleEntry { "doc-glossary"_s, AccessibilityRole::LandmarkDocRegion },
        RoleEntry { "doc-glossref"_s, AccessibilityRole::Link },
        RoleEntry { "doc-index"_s, AccessibilityRole::LandmarkNavigation },
        RoleEntry { "doc-introduction"_s, AccessibilityRole::LandmarkDocRegion },
        RoleEntry { "doc-noteref"_s, AccessibilityRole::Link },
        RoleEntry { "doc-notice"_s, AccessibilityRole::DocumentNote },
        RoleEntry { "doc-pagebreak"_s, AccessibilityRole::Splitter },
        RoleEntry { "doc-pagelist"_s, AccessibilityRole::LandmarkNavigation },
        RoleEntry { "doc-part"_s, AccessibilityRole::LandmarkDocRegion },
        RoleEntry { "doc-preface"_s, AccessibilityRole::LandmarkDocRegion },
        RoleEntry { "doc-prologue"_s, AccessibilityRole::LandmarkDocRegion },
        RoleEntry { "doc-pullquote"_s, AccessibilityRole::TextGroup },
        RoleEntry { "doc-qna"_s, AccessibilityRole::TextGroup },
        RoleEntry { "doc-subtitle"_s, AccessibilityRole::Heading },
        RoleEntry { "doc-tip"_s, AccessibilityRole::DocumentNote },
        RoleEntry { "doc-toc"_s, AccessibilityRole::LandmarkNavigation },
        RoleEntry { "emphasis"_s, AccessibilityRole::Emphasis },
        RoleEntry { "figure"_s, AccessibilityRole::Figure },
        RoleEntry { "generic"_s, AccessibilityRole::Generic },
        // The mappings for 'graphics-*' roles are defined in this spec: https://w3c.github.io/graphics-aam/
        RoleEntry { "graphics-document"_s, AccessibilityRole::GraphicsDocument },
        RoleEntry { "graphics-object"_s, AccessibilityRole::GraphicsObject },
        RoleEntry { "graphics-symbol"_s, AccessibilityRole::GraphicsSymbol },
        RoleEntry { "grid"_s, AccessibilityRole::Grid },
        RoleEntry { "gridcell"_s, AccessibilityRole::GridCell },
        RoleEntry { "table"_s, AccessibilityRole::Table },
        RoleEntry { "cell"_s, AccessibilityRole::Cell },
        RoleEntry { "columnheader"_s, AccessibilityRole::ColumnHeader },
        RoleEntry { "combobox"_s, AccessibilityRole::ComboBox },
        RoleEntry { "definition"_s, AccessibilityRole::Definition },
        RoleEntry { "document"_s, AccessibilityRole::Document },
        RoleEntry { "feed"_s, AccessibilityRole::Feed },
        RoleEntry { "form"_s, AccessibilityRole::Form },
        RoleEntry { "rowheader"_s, AccessibilityRole::RowHeader },
        RoleEntry { "group"_s, AccessibilityRole::Group },
        RoleEntry { "heading"_s, AccessibilityRole::Heading },
        // The "image" role is synonymous with the "img" role. https://w3c.github.io/aria/#image
        RoleEntry { "image"_s, AccessibilityRole::Image },
        RoleEntry { "img"_s, AccessibilityRole::Image },
        RoleEntry { "insertion"_s, AccessibilityRole::Insertion },
        RoleEntry { "link"_s, AccessibilityRole::Link },
        RoleEntry { "list"_s, AccessibilityRole::List },
        RoleEntry { "listitem"_s, AccessibilityRole::ListItem },
        RoleEntry { "listbox"_s, AccessibilityRole::ListBox },
        RoleEntry { "log"_s, AccessibilityRole::ApplicationLog },
        RoleEntry { "main"_s, AccessibilityRole::LandmarkMain },
        RoleEntry { "marquee"_s, AccessibilityRole::ApplicationMarquee },
        RoleEntry { "math"_s, AccessibilityRole::DocumentMath },
        RoleEntry { "mark"_s, AccessibilityRole::Mark },
        RoleEntry { "menu"_s, AccessibilityRole::Menu },
        RoleEntry { "menubar"_s, AccessibilityRole::MenuBar },
        RoleEntry { "menuitem"_s, AccessibilityRole::MenuItem },
        RoleEntry { "menuitemcheckbox"_s, AccessibilityRole::MenuItemCheckbox },
        RoleEntry { "menuitemradio"_s, AccessibilityRole::MenuItemRadio },
        RoleEntry { "meter"_s, AccessibilityRole::Meter },
        RoleEntry { "none"_s, AccessibilityRole::Presentational },
        RoleEntry { "note"_s, AccessibilityRole::DocumentNote },
        RoleEntry { "navigation"_s, AccessibilityRole::LandmarkNavigation },
        RoleEntry { "option"_s, AccessibilityRole::ListBoxOption },
        RoleEntry { "paragraph"_s, AccessibilityRole::Paragraph },
        RoleEntry { "presentation"_s, AccessibilityRole::Presentational },
        RoleEntry { "progressbar"_s, AccessibilityRole::ProgressIndicator },
        RoleEntry { "radio"_s, AccessibilityRole::RadioButton },
        RoleEntry { "radiogroup"_s, AccessibilityRole::RadioGroup },
        RoleEntry { "region"_s, AccessibilityRole::LandmarkRegion },
        RoleEntry { "row"_s, AccessibilityRole::Row },
        RoleEntry { "rowgroup"_s, AccessibilityRole::RowGroup },
        RoleEntry { "scrollbar"_s, AccessibilityRole::ScrollBar },
        RoleEntry { "search"_s, AccessibilityRole::LandmarkSearch },
        RoleEntry { "searchbox"_s, AccessibilityRole::SearchField },
        RoleEntry { "sectionfooter"_s, AccessibilityRole::SectionFooter },
        RoleEntry { "sectionheader"_s, AccessibilityRole::SectionHeader },
        RoleEntry { "separator"_s, AccessibilityRole::Splitter },
        RoleEntry { "slider"_s, AccessibilityRole::Slider },
        RoleEntry { "spinbutton"_s, AccessibilityRole::SpinButton },
        RoleEntry { "status"_s, AccessibilityRole::ApplicationStatus },
        RoleEntry { "subscript"_s, AccessibilityRole::Subscript },
        RoleEntry { "suggestion"_s, AccessibilityRole::Suggestion },
        RoleEntry { "superscript"_s, AccessibilityRole::Superscript },
        RoleEntry { "strong"_s, AccessibilityRole::Strong },
        RoleEntry { "switch"_s, AccessibilityRole::Switch },
        RoleEntry { "tab"_s, AccessibilityRole::Tab },
        RoleEntry { "tablist"_s, AccessibilityRole::TabList },
        RoleEntry { "tabpanel"_s, AccessibilityRole::TabPanel },
        RoleEntry { "text"_s, AccessibilityRole::StaticText },
        RoleEntry { "textbox"_s, AccessibilityRole::TextField },
        RoleEntry { "term"_s, AccessibilityRole::Term },
        RoleEntry { "time"_s, AccessibilityRole::Time },
        RoleEntry { "timer"_s, AccessibilityRole::ApplicationTimer },
        RoleEntry { "toolbar"_s, AccessibilityRole::Toolbar },
        RoleEntry { "tooltip"_s, AccessibilityRole::UserInterfaceTooltip },
        RoleEntry { "tree"_s, AccessibilityRole::Tree },
        RoleEntry { "treegrid"_s, AccessibilityRole::TreeGrid },
        RoleEntry { "treeitem"_s, AccessibilityRole::TreeItem }
    };

    gAriaRoleMap = new ARIARoleMap;
    gAriaReverseRoleMap = new ReverseRoleMap;
    size_t roleLength = std::size(roles);
    for (size_t i = 0; i < roleLength; ++i) {
        gAriaRoleMap->set(roles[i].ariaRole, roles[i].webcoreRole);
        gAriaReverseRoleMap->set(std::to_underlying(roles[i].webcoreRole), roles[i].ariaRole);
    }

    // Create specific synonyms for the computedRole which is used in WPT tests and the accessibility inspector.
    gAriaReverseRoleMap->set(std::to_underlying(AccessibilityRole::DateTime), "textbox"_s);
    gAriaReverseRoleMap->set(std::to_underlying(AccessibilityRole::TextArea), "textbox"_s);

    gAriaReverseRoleMap->set(std::to_underlying(AccessibilityRole::DescriptionListDetail), "definition"_s);
    gAriaReverseRoleMap->set(std::to_underlying(AccessibilityRole::DescriptionListTerm), "term"_s);
    gAriaReverseRoleMap->set(std::to_underlying(AccessibilityRole::Details), "group"_s);
    gAriaReverseRoleMap->set(std::to_underlying(AccessibilityRole::Image), "image"_s);
    gAriaReverseRoleMap->set(std::to_underlying(AccessibilityRole::ListBoxOption), "option"_s);
    gAriaReverseRoleMap->set(std::to_underlying(AccessibilityRole::MenuListOption), "option"_s);
    gAriaReverseRoleMap->set(std::to_underlying(AccessibilityRole::Presentational), "none"_s);
}

static ARIARoleMap& ariaRoleMap()
{
    initializeAriaRoleMap();
    return *gAriaRoleMap;
}

static ReverseRoleMap& mutableReverseRoleMap()
{
    initializeAriaRoleMap();
    return *gAriaReverseRoleMap;
}

AccessibilityRole ariaRoleToWebCoreRole(const String& value)
{
    return ariaRoleToWebCoreRole(value, [] (const AccessibilityRole&) {
        return false;
    });
}

AccessibilityRole ariaRoleToWebCoreRole(const String& value, NOESCAPE const Function<bool(const AccessibilityRole&)>& skipRole)
{
    if (value.isNull() || value.isEmpty())
        return AccessibilityRole::Unknown;
    auto simplifiedValue = value.simplifyWhiteSpace(isASCIIWhitespace);
    for (auto roleName : StringView(simplifiedValue).split(' ')) {
        AccessibilityRole role = ariaRoleMap().get<ASCIICaseInsensitiveStringViewHashTranslator>(roleName);
        if (skipRole(role))
            continue;

        if (std::to_underlying(role))
            return role;
    }
    return AccessibilityRole::Unknown;
}

const ReverseRoleMap& reverseRoleMap()
{
    return mutableReverseRoleMap();
}

} // namespace ARIARoles
} // namespace WebCore

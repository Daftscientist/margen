// SPDX-License-Identifier: MIT OR Apache-2.0
// Copyright (c) 2026 Margen contributors
//
// C ABI over WebKit's style resolution on a DOM tree created by the domtree crate: the style layer registration, the
// environment (viewport, page zoom, device pixel ratio, colour scheme, media type and user preferences) a document without a host is styled
// for, computed values by property name, and the CSS object model (style sheets, rules, declarations, getComputedStyle(),
// matchMedia() and the CSS namespace), which are WebKit's own CSSOM classes handed across as owning handles.
// Nodes and documents are the raw `WebCore::Node*` handles of domtree's C ABI, and every function runs on the process's
// engine thread (margen_wtf::engine). No render tree, layout or page is behind it: values are computed values (what
// the cascade and the style builder produce), never used values that need a laid-out box.
#include "config.h"
#include "CSSPropertyNames.h"
#include "CSSPropertyParser.h"
#include "CSSSerializationContext.h"
#include "CSSValuePool.h"
#include "ComputedStyleSerializer.h"
#include "CSSComputedStyleDeclaration.h"
#include "CSSConditionRule.h"
#include "CSSContainerRule.h"
#include "CSSCounterStyleRule.h"
#include "CSSFontFaceDescriptors.h"
#include "CSSFontFaceRule.h"
#include "CSSFontPaletteValuesRule.h"
#include "CSSGroupingRule.h"
#include "CSSKeyframeRule.h"
#include "CSSKeyframesRule.h"
#include "CSSMathClamp.h"
#include "CSSMathInvert.h"
#include "CSSMathMax.h"
#include "CSSMathMin.h"
#include "CSSMathNegate.h"
#include "CSSMathProduct.h"
#include "CSSMathSum.h"
#include "CSSMatrixComponent.h"
#include "CSSLayerBlockRule.h"
#include "CSSLayerStatementRule.h"
#include "CSSNestedDeclarations.h"
#include "CSSNumericArray.h"
#include "CSSOMKeywordValue.h"
#include "CSSPageDescriptors.h"
#include "CSSPageRule.h"
#include "CSSPerspective.h"
#include "CSSPropertyRule.h"
#include "CSSRotate.h"
#include "CSSRule.h"
#include "CSSRuleList.h"
#include "CSSScale.h"
#include "CSSSkew.h"
#include "CSSSkewX.h"
#include "CSSSkewY.h"
#include "CSSStyleDeclaration.h"
#include "CSSStyleProperties.h"
#include "CSSStyleRule.h"
#include "CSSStyleSheet.h"
#include "CSSStyleValue.h"
#include "CSSTransformComponent.h"
#include "CSSTransformValue.h"
#include "CSSTranslate.h"
#include "CSSUnitValue.h"
#include "DOMCSSCustomPropertyDescriptor.h"
#include "DOMCSSNamespace.h"
#include "DOMCSSRegisterCustomProperty.h"
#include "DOMMatrix.h"
#include "Event.h"
#include "EventListener.h"
#include "EventNames.h"
#include "MediaList.h"
#include "MediaQueryList.h"
#include "MediaQueryListEvent.h"
#include "MediaQueryMatcher.h"
#include "NodeDocument.h"
#include "PseudoElementUtilities.h"
#include "RendererFreeDocumentUpdateDriver.h"
#include "ShadowRoot.h"
#include "StylePropertyMapReadOnly.h"
#include "StyleRuleType.h"
#include "StyleSheetList.h"
#include "DOMLayerRegistry.h"
#include "DOMStyleLayer.h"
#include "Document.h"
#include "DocumentInlines.h"
#include "Element.h"
#include "ExceptionOr.h"
#include "HTMLStyleElement.h"
#include "StyleComputedStyle.h"
#include "StyledElement.h"
#include "StyleDocumentScope.h"
#include "StyleStandaloneViewport.h"
#include "StyleThemeAdwaita.h"
#include <cstdlib>
#include <cstring>
#include <wtf/text/AtomString.h>
#include <wtf/text/WTFString.h>

// A node handle of margen/domtree.h is the engine's Node; the CSSOM handles of margen/cssstyle.h are the engine's CSSOM
// objects, and a change listener is the MediaChangeListener below.
namespace WebCore {
class CSSRule;
class CSSStyleDeclaration;
class CSSStyleSheet;
class MediaQueryList;
class Node;
}
namespace {
class MediaChangeListener;
}
#define MARGEN_DOMTREE_HANDLE_TYPES
typedef WebCore::Node margen_dom_node;
#define MARGEN_CSSSTYLE_HANDLE_TYPES
typedef WebCore::CSSStyleSheet margen_cssstyle_sheet;
typedef WebCore::CSSRule margen_cssstyle_rule;
typedef WebCore::CSSStyleDeclaration margen_cssstyle_declaration;
typedef WebCore::MediaQueryList margen_cssstyle_media_query_list;
typedef MediaChangeListener margen_cssstyle_listener;
#include <margen/cssstyle.h>

// Every C function defined here is declared in margen/cssstyle.h, which the compiler checks it against.
#pragma clang diagnostic error "-Wmissing-prototypes"

using namespace WebCore;

// margen_dom_error_code() (margen/domtree.h) is the C ABI number of a DOMException: its legacy code, or 1000 plus WebKit's
// own for a newer name.

namespace {

String fromUTF8(const char* data, size_t length)
{
    return String::fromUTF8(std::span<const char8_t> { reinterpret_cast<const char8_t*>(data), length });
}

char* copyOut(const String& string, size_t* length)
{
    auto utf8 = string.utf8();
    auto size = utf8.length();
    auto* out = static_cast<char*>(std::malloc(size + 1));
    std::memcpy(out, utf8.data(), size);
    out[size] = 0;
    if (length)
        *length = size;
    return out;
}

// The computed style of a connected element, resolved (with its ancestors) when missing or out of date, as
// Element::computedStyle() and getComputedStyle() resolve it for an element without a renderer. In a document with a style
// composer the document's style update comes first: only it applies the animations and starts the transitions that are due.
const Style::ComputedStyle* resolvedStyle(Element& element)
{
    if (!element.isConnected())
        return nullptr;
    if (Ref document = element.document(); !isRendererFree(document))
        document->updateStyleIfNeeded();
    return DOMLayerRegistry::style().resolveComputedStyle(element, ResolveComputedStyleMode::Normal);
}

// The number a failed operation reports across the C ABI, as domtree's functions do (its DOMException legacy code, 12 for
// SyntaxError, 1 for IndexSizeError...), and the one for "this does not apply to that node".
constexpr int notApplicable = -1;

int errorCode(ExceptionCode exceptionCode)
{
    return margen_dom_error_code(static_cast<uint8_t>(exceptionCode));
}

template<typename T> int code(const ExceptionOr<T>& result) { return result.hasException() ? errorCode(result.exception().code()) : 0; }

// The string a function returns for the web's `null`.
char* copyOutNullable(const String& string, size_t* length)
{
    if (string.isNull())
        return nullptr;
    return copyOut(string, length);
}

// Hands a new reference to `object` across: the caller owns it and releases it with its `_release` function.
template<typename T> T* handOver(T* object)
{
    if (object)
        object->ref();
    return object;
}

// The tree scope (a document or a shadow root) that `node` is the root of, or null.
TreeScope* treeScopeOf(Node* node)
{
    if (auto* document = dynamicDowncast<Document>(node))
        return document;
    if (auto* shadowRoot = dynamicDowncast<ShadowRoot>(node))
        return shadowRoot;
    return nullptr;
}

// `document.styleSheets` or `shadowRoot.styleSheets`.
StyleSheetList* styleSheetListOf(Node* node)
{
    if (RefPtr document = dynamicDowncast<Document>(node))
        return &document->styleSheets();
    if (RefPtr shadowRoot = dynamicDowncast<ShadowRoot>(node))
        return &shadowRoot->styleSheets();
    return nullptr;
}

// The rules a rule holds, for the kinds that hold rules.
CSSRuleList* childRulesOf(CSSRule& rule)
{
    if (auto* grouping = dynamicDowncast<CSSGroupingRule>(rule))
        return &grouping->cssRules();
    if (auto* style = dynamicDowncast<CSSStyleRule>(rule))
        return &style->cssRules();
    if (auto* keyframes = dynamicDowncast<CSSKeyframesRule>(rule))
        return &keyframes->cssRules();
    return nullptr;
}

// A change listener of a MediaQueryList: calls a C function with the event's media and matches. The context belongs to the
// listener, which frees it when it is destroyed (once it is removed from the list and its handle is released).
class MediaChangeListener final : public EventListener {
public:
    static Ref<MediaChangeListener> create(margen_cssstyle_media_change_callback callback, margen_cssstyle_context_free freeContext, void* context)
    {
        return adoptRef(*new MediaChangeListener(callback, freeContext, context));
    }

    ~MediaChangeListener()
    {
        if (m_freeContext)
            m_freeContext(m_context);
    }

private:
    MediaChangeListener(margen_cssstyle_media_change_callback callback, margen_cssstyle_context_free freeContext, void* context)
        : EventListener(CPPEventListenerType)
        , m_callback(callback)
        , m_freeContext(freeContext)
        , m_context(context)
    {
    }

    void handleEvent(ScriptExecutionContext&, Event& event) final
    {
        if (event.interfaceType() != EventInterfaceType::MediaQueryListEvent)
            return;
        auto& change = static_cast<MediaQueryListEvent&>(event);
        auto media = change.media().utf8();
        m_callback(m_context, media.data(), media.length(), change.matches());
    }

    margen_cssstyle_media_change_callback m_callback;
    margen_cssstyle_context_free m_freeContext;
    void* m_context;
};

// The environment's numbers for a pointing device (MARGEN_CSSSTYLE_POINTER_*).
std::optional<Style::StandalonePointingDevice> pointingDevice(int number)
{
    bool canHover = number & MARGEN_CSSSTYLE_POINTER_HOVERS;
    switch (number & ~MARGEN_CSSSTYLE_POINTER_HOVERS) {
    case MARGEN_CSSSTYLE_POINTER_COARSE:
        return Style::StandalonePointingDevice { PointerCharacteristics::Coarse, canHover };
    case MARGEN_CSSSTYLE_POINTER_FINE:
        return Style::StandalonePointingDevice { PointerCharacteristics::Fine, canHover };
    default:
        return std::nullopt;
    }
}

int pointingDeviceNumber(const std::optional<Style::StandalonePointingDevice>& device)
{
    if (!device)
        return MARGEN_CSSSTYLE_POINTER_NONE;
    int accuracy = device->accuracy == PointerCharacteristics::Coarse ? MARGEN_CSSSTYLE_POINTER_COARSE : MARGEN_CSSSTYLE_POINTER_FINE;
    return accuracy | (device->canHover ? MARGEN_CSSSTYLE_POINTER_HOVERS : 0);
}

// Writes a CSS Typed OM value and its parts as the flat list that margen_cssstyle_computed_typed_value() returns.
class TypedValueWriter {
public:
    void write(CSSStyleValue& value)
    {
        if (RefPtr keyword = dynamicDowncast<CSSOMKeywordValue>(value)) {
            append(MARGEN_CSSSTYLE_TYPED_KEYWORD, keyword->value());
            return;
        }
        if (RefPtr transform = dynamicDowncast<CSSTransformValue>(value)) {
            auto index = append(MARGEN_CSSSTYLE_TYPED_TRANSFORM, transform->toString());
            m_values[index].is_2d = transform->is2D();
            for (size_t i = 0; i < transform->length(); ++i) {
                RefPtr component = transform->item(i);
                writeComponent(*component);
                ++m_values[index].part_count;
            }
            return;
        }
        if (RefPtr numeric = dynamicDowncast<CSSNumericValue>(value)) {
            writeNumeric(*numeric);
            return;
        }
        int kind = MARGEN_CSSSTYLE_TYPED_OTHER;
        if (value.styleValueType() == CSSStyleValueType::CSSUnparsedValue)
            kind = MARGEN_CSSSTYLE_TYPED_UNPARSED;
        else if (value.styleValueType() == CSSStyleValueType::CSSStyleImageValue)
            kind = MARGEN_CSSSTYLE_TYPED_IMAGE;
        append(kind, value.toString());
    }

    // The list, which margen_cssstyle_typed_values_free() frees.
    margen_cssstyle_typed_value* release(size_t* count)
    {
        *count = m_values.size();
        auto size = m_values.size() * sizeof(margen_cssstyle_typed_value);
        auto* values = static_cast<margen_cssstyle_typed_value*>(std::malloc(size));
        std::memcpy(values, m_values.span().data(), size);
        return values;
    }

private:
    size_t append(int kind, const String& text)
    {
        margen_cssstyle_typed_value value { };
        value.kind = kind;
        value.text = copyOut(text, &value.text_length);
        m_values.append(value);
        return m_values.size() - 1;
    }

    void writeUnit(double number, ASCIILiteral unit, const String& text)
    {
        auto& value = m_values[append(MARGEN_CSSSTYLE_TYPED_UNIT, text)];
        value.number = number;
        value.unit = copyOut(String { unit }, &value.unit_length);
    }

    void writeMath(int kind, const CSSNumericValue& value, std::initializer_list<const CSSNumericValue*> parts)
    {
        auto index = append(kind, value.toString());
        m_values[index].part_count = parts.size();
        for (auto* part : parts)
            writeNumeric(*part);
    }

    void writeMath(int kind, const CSSNumericValue& value, const CSSNumericArray& parts)
    {
        auto index = append(kind, value.toString());
        m_values[index].part_count = parts.length();
        for (auto& part : parts.array())
            writeNumeric(part.get());
    }

    void writeNumeric(const CSSNumericValue& value)
    {
        if (auto* unit = dynamicDowncast<CSSUnitValue>(value))
            writeUnit(unit->value(), unit->unit(), unit->toString());
        else if (auto* sum = dynamicDowncast<CSSMathSum>(value))
            writeMath(MARGEN_CSSSTYLE_TYPED_SUM, value, sum->values());
        else if (auto* product = dynamicDowncast<CSSMathProduct>(value))
            writeMath(MARGEN_CSSSTYLE_TYPED_PRODUCT, value, product->values());
        else if (auto* minimum = dynamicDowncast<CSSMathMin>(value))
            writeMath(MARGEN_CSSSTYLE_TYPED_MIN, value, minimum->values());
        else if (auto* maximum = dynamicDowncast<CSSMathMax>(value))
            writeMath(MARGEN_CSSSTYLE_TYPED_MAX, value, maximum->values());
        else if (auto* negate = dynamicDowncast<CSSMathNegate>(value))
            writeMath(MARGEN_CSSSTYLE_TYPED_NEGATE, value, { &negate->value() });
        else if (auto* invert = dynamicDowncast<CSSMathInvert>(value))
            writeMath(MARGEN_CSSSTYLE_TYPED_INVERT, value, { &invert->value() });
        else if (auto* clamp = dynamicDowncast<CSSMathClamp>(value))
            writeMath(MARGEN_CSSSTYLE_TYPED_CLAMP, value, { &clamp->lower(), &clamp->value(), &clamp->upper() });
        else
            append(MARGEN_CSSSTYLE_TYPED_OTHER, value.toString());
    }

    void writeNumberish(const CSSNumberish& number)
    {
        WTF::switchOn(number,
            [&](double value) { writeUnit(value, "number"_s, String::number(value)); },
            [&](const Ref<CSSNumericValue>& value) { writeNumeric(value.get()); }
        );
    }

    void writeComponent(CSSTransformComponent& component)
    {
        auto begin = [&](int kind, size_t partCount) {
            auto& value = m_values[append(kind, component.toString())];
            value.is_2d = component.is2D();
            value.part_count = partCount;
        };
        switch (component.transformType()) {
        case CSSTransformType::Translate: {
            auto& translate = downcast<CSSTranslate>(component);
            begin(MARGEN_CSSSTYLE_TYPED_TRANSLATE, 3);
            writeNumeric(translate.x());
            writeNumeric(translate.y());
            writeNumeric(translate.z());
            return;
        }
        case CSSTransformType::Rotate: {
            auto& rotate = downcast<CSSRotate>(component);
            begin(MARGEN_CSSSTYLE_TYPED_ROTATE, 4);
            writeNumberish(rotate.x());
            writeNumberish(rotate.y());
            writeNumberish(rotate.z());
            writeNumeric(rotate.angle());
            return;
        }
        case CSSTransformType::Scale: {
            auto& scale = downcast<CSSScale>(component);
            begin(MARGEN_CSSSTYLE_TYPED_SCALE, 3);
            writeNumberish(scale.x());
            writeNumberish(scale.y());
            writeNumberish(scale.z());
            return;
        }
        case CSSTransformType::Skew: {
            auto& skew = downcast<CSSSkew>(component);
            begin(MARGEN_CSSSTYLE_TYPED_SKEW, 2);
            writeNumeric(skew.ax());
            writeNumeric(skew.ay());
            return;
        }
        case CSSTransformType::SkewX:
            begin(MARGEN_CSSSTYLE_TYPED_SKEW_X, 1);
            writeNumeric(downcast<CSSSkewX>(component).ax());
            return;
        case CSSTransformType::SkewY:
            begin(MARGEN_CSSSTYLE_TYPED_SKEW_Y, 1);
            writeNumeric(downcast<CSSSkewY>(component).ay());
            return;
        case CSSTransformType::Perspective:
            begin(MARGEN_CSSSTYLE_TYPED_PERSPECTIVE, 1);
            WTF::switchOn(downcast<CSSPerspective>(component).length(),
                [&](const Ref<CSSNumericValue>& length) { writeNumeric(length.get()); },
                [&](const String& keyword) { append(MARGEN_CSSSTYLE_TYPED_KEYWORD, keyword); },
                [&](const Ref<CSSOMKeywordValue>& keyword) { append(MARGEN_CSSSTYLE_TYPED_KEYWORD, keyword->value()); }
            );
            return;
        case CSSTransformType::MatrixComponent: {
            auto& matrix = downcast<CSSMatrixComponent>(component).matrix();
            begin(MARGEN_CSSSTYLE_TYPED_MATRIX, 16);
            for (double number : { matrix.m11(), matrix.m12(), matrix.m13(), matrix.m14(), matrix.m21(), matrix.m22(), matrix.m23(), matrix.m24(),
                matrix.m31(), matrix.m32(), matrix.m33(), matrix.m34(), matrix.m41(), matrix.m42(), matrix.m43(), matrix.m44() })
                writeUnit(number, "number"_s, String::number(number));
            return;
        }
        }
        RELEASE_ASSERT_NOT_REACHED();
    }

    Vector<margen_cssstyle_typed_value> m_values;
};

} // namespace

extern "C" {

// Installs the style theme (Adwaita: system colours and the form control styles) and registers the style layer with the
// DOM layer registry, which the DOM asks for style sheets, style resolution and media queries; without it a document
// has no style. Called once, by the Rust side's STYLE_LAYER initializer on the engine thread, before any other function
// here. The integrated engine installs the same theme and registers the same layer (registerEngineDOMLayers()).
void margen_cssstyle_register_layer()
{
    initializeDefaultStyleTheme();
    registerStyleLayer();
}

// Gives a document without a host (every document the domtree crate creates) the viewport size, page zoom, device scale
// factor, colour scheme and media type in `environment`, replacing an earlier one (see margen/cssstyle.h).
int margen_cssstyle_set_environment(Node* documentNode, const margen_cssstyle_environment_values* environment)
{
    RefPtr document = dynamicDowncast<Document>(documentNode);
    if (!document)
        return 0;
    if (!(environment->page_zoom_factor > 0) || !(environment->device_scale_factor > 0))
        return 0;
    Style::StandaloneViewport viewport;
    viewport.size = IntSize(clampTo<int>(environment->width), clampTo<int>(environment->height));
    viewport.pageZoomFactor = environment->page_zoom_factor;
    viewport.deviceScaleFactor = environment->device_scale_factor;
    viewport.colorScheme = environment->color_scheme ? Style::StandaloneColorScheme::Dark : Style::StandaloneColorScheme::Light;
    viewport.mediaType = environment->media_type ? Style::StandaloneMediaType::Print : Style::StandaloneMediaType::Screen;
    viewport.contrast = environment->contrast == 1 ? Style::StandaloneContrast::More : environment->contrast == 2 ? Style::StandaloneContrast::Less : Style::StandaloneContrast::NoPreference;
    viewport.prefersReducedMotion = environment->reduced_motion;
    viewport.forcedColors = environment->forced_colors;
    viewport.primaryPointer = pointingDevice(environment->primary_pointer);
    viewport.secondPointer = pointingDevice(environment->second_pointer);
    return Style::setStandaloneViewport(*document, viewport);
}

// Reads the environment `margen_cssstyle_set_environment` gave the document. Returns 1, or 0 when `documentNode` is not a
// document, the document has a host, or it was never given an environment.
int margen_cssstyle_environment(Node* documentNode, margen_cssstyle_environment_values* environment)
{
    RefPtr document = dynamicDowncast<Document>(documentNode);
    if (!document || document->hasHost())
        return 0;
    auto* standalone = Style::documentScope(*document).standaloneEnvironment();
    if (!standalone)
        return 0;
    auto& viewport = standalone->viewport();
    environment->width = viewport.size.width();
    environment->height = viewport.size.height();
    environment->page_zoom_factor = viewport.pageZoomFactor;
    environment->device_scale_factor = viewport.deviceScaleFactor;
    environment->color_scheme = viewport.colorScheme == Style::StandaloneColorScheme::Dark;
    environment->media_type = viewport.mediaType == Style::StandaloneMediaType::Print;
    environment->contrast = static_cast<int>(viewport.contrast);
    environment->reduced_motion = viewport.prefersReducedMotion;
    environment->forced_colors = viewport.forcedColors;
    environment->primary_pointer = pointingDeviceNumber(viewport.primaryPointer);
    environment->second_pointer = pointingDeviceNumber(viewport.secondPointer);
    return 1;
}

// The computed value of a property of an element, serialized as getComputedStyle() serializes computed values: a
// longhand, a shorthand, or a custom property (`--name`). Returns a UTF-8 string (free it with margen_cssstyle_string_free()), or
// null when the node is not a connected element (status 1) or the property name is unknown (status 2).
char* margen_cssstyle_computed_value(Node* node, const char* name, size_t nameLength, size_t* outLength, int* status)
{
    *status = 0;
    RefPtr element = dynamicDowncast<Element>(node);
    auto* style = element ? resolvedStyle(*element) : nullptr;
    if (!style) {
        *status = 1;
        return nullptr;
    }
    auto propertyName = fromUTF8(name, nameLength);
    CSS::SerializationContext context;
    if (propertyName.startsWith("--"_s))
        return copyOut(Style::ComputedStyleSerializer::customPropertyValueSerialization(*style, AtomString { propertyName }, context), outLength);
    auto property = cssPropertyID(propertyName);
    if (property == CSSPropertyInvalid) {
        *status = 2;
        return nullptr;
    }
    return copyOut(Style::ComputedStyleSerializer::propertyValueSerialization(*style, property, context, CSSValuePool::singleton()), outLength);
}

// Frees a string returned by a margen_cssstyle_* function. The strings are allocated here, so they are freed here.
void margen_cssstyle_string_free(char* string)
{
    std::free(string);
}

// MARK: The CSSOM
//
// (see margen/cssstyle.h) WebKit's CSSOM objects, handed across as owning handles. Each function is the web's member of the
// same name and does what the bindings of a browser do: call the member, turn its exception into a code.

// MARK: Style sheets

margen_cssstyle_sheet* margen_cssstyle_sheet_of(Node* styleElement)
{
    RefPtr style = dynamicDowncast<HTMLStyleElement>(styleElement);
    return style ? handOver(style->sheet()) : nullptr;
}

unsigned margen_cssstyle_sheet_list_length(Node* node)
{
    RefPtr list = styleSheetListOf(node);
    return list ? list->length() : 0;
}

margen_cssstyle_sheet* margen_cssstyle_sheet_list_item(Node* node, unsigned index)
{
    RefPtr list = styleSheetListOf(node);
    if (!list)
        return nullptr;
    RefPtr sheet = dynamicDowncast<CSSStyleSheet>(list->item(index));
    return handOver(sheet.get());
}

int margen_cssstyle_sheet_new(Node* documentNode, bool hasBaseURL, const char* baseURL, size_t baseURLLength, const char* media, size_t mediaLength, bool disabled, CSSStyleSheet** out)
{
    *out = nullptr;
    RefPtr document = dynamicDowncast<Document>(documentNode);
    if (!document)
        return notApplicable;
    CSSStyleSheet::Init init;
    // A null base URL means "the document's"; an empty one is resolved like any other.
    init.baseURL = hasBaseURL ? fromUTF8(baseURL, baseURLLength) : String();
    init.media = fromUTF8(media, mediaLength);
    init.disabled = disabled;
    auto result = CSSStyleSheet::create(*document, WTF::move(init));
    if (result.hasException())
        return errorCode(result.exception().code());
    *out = &result.releaseReturnValue().leakRef();
    return 0;
}

CSSStyleSheet* margen_cssstyle_sheet_retain(CSSStyleSheet* sheet)
{
    return handOver(sheet);
}

void margen_cssstyle_sheet_release(CSSStyleSheet* sheet)
{
    if (sheet)
        sheet->deref();
}

int margen_cssstyle_sheet_replace_sync(CSSStyleSheet* sheet, const char* text, size_t textLength)
{
    return code(sheet->replaceSync(fromUTF8(text, textLength)));
}

unsigned margen_cssstyle_sheet_rule_count(CSSStyleSheet* sheet)
{
    return sheet->length();
}

CSSRule* margen_cssstyle_sheet_rule(CSSStyleSheet* sheet, unsigned index)
{
    return handOver(sheet->item(index));
}

int margen_cssstyle_sheet_insert_rule(CSSStyleSheet* sheet, const char* rule, size_t ruleLength, unsigned index, unsigned* inserted)
{
    auto result = sheet->insertRule(fromUTF8(rule, ruleLength), index);
    if (result.hasException())
        return errorCode(result.exception().code());
    *inserted = result.returnValue();
    return 0;
}

int margen_cssstyle_sheet_delete_rule(CSSStyleSheet* sheet, unsigned index)
{
    return code(sheet->deleteRule(index));
}

bool margen_cssstyle_sheet_disabled(CSSStyleSheet* sheet)
{
    return sheet->disabled();
}

void margen_cssstyle_sheet_set_disabled(CSSStyleSheet* sheet, bool disabled)
{
    sheet->setDisabled(disabled);
}

char* margen_cssstyle_sheet_media_text(CSSStyleSheet* sheet, size_t* length)
{
    RefPtr media = sheet->media();
    return copyOut(media ? media->mediaText() : emptyString(), length);
}

void margen_cssstyle_sheet_set_media_text(CSSStyleSheet* sheet, const char* media, size_t mediaLength)
{
    if (RefPtr list = sheet->media())
        list->setMediaText(fromUTF8(media, mediaLength));
}

char* margen_cssstyle_sheet_title(CSSStyleSheet* sheet, size_t* length)
{
    return copyOutNullable(sheet->title(), length);
}

char* margen_cssstyle_sheet_href(CSSStyleSheet* sheet, size_t* length)
{
    return copyOutNullable(sheet->href(), length);
}

Node* margen_cssstyle_sheet_owner_node(CSSStyleSheet* sheet)
{
    return handOver(sheet->ownerNode());
}

// MARK: Adopted style sheets

unsigned margen_cssstyle_adopted_sheet_count(Node* node)
{
    auto* scope = treeScopeOf(node);
    return scope ? scope->adoptedStyleSheets().size() : 0;
}

CSSStyleSheet* margen_cssstyle_adopted_sheet(Node* node, unsigned index)
{
    auto* scope = treeScopeOf(node);
    if (!scope)
        return nullptr;
    auto sheets = scope->adoptedStyleSheets();
    if (index >= sheets.size())
        return nullptr;
    return handOver(sheets[index].ptr());
}

int margen_cssstyle_set_adopted_sheets(Node* node, CSSStyleSheet* const* sheets, size_t count)
{
    auto* scope = treeScopeOf(node);
    if (!scope)
        return notApplicable;
    Vector<Ref<CSSStyleSheet>> list;
    list.reserveInitialCapacity(count);
    for (size_t i = 0; i < count; ++i)
        list.append(*sheets[i]);
    return code(scope->setAdoptedStyleSheets(WTF::move(list)));
}

// MARK: Rules

CSSRule* margen_cssstyle_rule_retain(CSSRule* rule)
{
    return handOver(rule);
}

void margen_cssstyle_rule_release(CSSRule* rule)
{
    if (rule)
        rule->deref();
}

unsigned margen_cssstyle_rule_kind(CSSRule* rule)
{
    return static_cast<unsigned>(rule->styleRuleType());
}

char* margen_cssstyle_rule_css_text(CSSRule* rule, size_t* length)
{
    return copyOut(rule->cssText(), length);
}

CSSStyleSheet* margen_cssstyle_rule_parent_sheet(CSSRule* rule)
{
    return handOver(rule->parentStyleSheet());
}

char* margen_cssstyle_rule_selector_text(CSSRule* rule, size_t* length)
{
    if (auto* style = dynamicDowncast<CSSStyleRule>(*rule))
        return copyOut(style->selectorText(), length);
    if (auto* page = dynamicDowncast<CSSPageRule>(*rule))
        return copyOut(page->selectorText(), length);
    return nullptr;
}

int margen_cssstyle_rule_set_selector_text(CSSRule* rule, const char* selector, size_t selectorLength)
{
    if (RefPtr style = dynamicDowncast<CSSStyleRule>(*rule)) {
        style->setSelectorText(fromUTF8(selector, selectorLength));
        return 0;
    }
    if (RefPtr page = dynamicDowncast<CSSPageRule>(*rule)) {
        page->setSelectorText(fromUTF8(selector, selectorLength));
        return 0;
    }
    return notApplicable;
}

CSSStyleDeclaration* margen_cssstyle_rule_style(CSSRule* rule)
{
    if (auto* style = dynamicDowncast<CSSStyleRule>(*rule))
        return handOver<CSSStyleDeclaration>(&style->style());
    if (auto* fontFace = dynamicDowncast<CSSFontFaceRule>(*rule))
        return handOver<CSSStyleDeclaration>(&fontFace->style());
    if (auto* page = dynamicDowncast<CSSPageRule>(*rule))
        return handOver<CSSStyleDeclaration>(&page->style());
    if (auto* keyframe = dynamicDowncast<CSSKeyframeRule>(*rule))
        return handOver<CSSStyleDeclaration>(&keyframe->style());
    if (auto* nested = dynamicDowncast<CSSNestedDeclarations>(*rule))
        return handOver<CSSStyleDeclaration>(&nested->style());
    return nullptr;
}

int margen_cssstyle_rule_child_count(CSSRule* rule, unsigned* count)
{
    RefPtr rules = childRulesOf(*rule);
    if (!rules)
        return notApplicable;
    *count = rules->length();
    return 0;
}

CSSRule* margen_cssstyle_rule_child(CSSRule* rule, unsigned index)
{
    RefPtr rules = childRulesOf(*rule);
    return rules ? handOver(rules->item(index)) : nullptr;
}

int margen_cssstyle_rule_insert_rule(CSSRule* rule, const char* text, size_t textLength, unsigned index, unsigned* inserted)
{
    auto insert = [&]() -> std::optional<ExceptionOr<unsigned>> {
        if (RefPtr grouping = dynamicDowncast<CSSGroupingRule>(*rule))
            return grouping->insertRule(fromUTF8(text, textLength), index);
        if (RefPtr style = dynamicDowncast<CSSStyleRule>(*rule))
            return style->insertRule(fromUTF8(text, textLength), index);
        return std::nullopt;
    };
    auto result = insert();
    if (!result)
        return notApplicable;
    if (result->hasException())
        return errorCode(result->exception().code());
    *inserted = result->returnValue();
    return 0;
}

int margen_cssstyle_rule_delete_rule(CSSRule* rule, unsigned index)
{
    if (RefPtr grouping = dynamicDowncast<CSSGroupingRule>(*rule))
        return code(grouping->deleteRule(index));
    if (RefPtr style = dynamicDowncast<CSSStyleRule>(*rule))
        return code(style->deleteRule(index));
    return notApplicable;
}

char* margen_cssstyle_rule_condition_text(CSSRule* rule, size_t* length)
{
    // A condition rule is a kind of grouping rule, and is told apart from the other grouping rules.
    auto* grouping = dynamicDowncast<CSSGroupingRule>(*rule);
    if (auto* condition = grouping ? dynamicDowncast<CSSConditionRule>(*grouping) : nullptr)
        return copyOut(condition->conditionText(), length);
    return nullptr;
}

char* margen_cssstyle_rule_name(CSSRule* rule, size_t* length)
{
    if (auto* layer = dynamicDowncast<CSSLayerBlockRule>(*rule))
        return copyOut(layer->name(), length);
    if (auto* layers = dynamicDowncast<CSSLayerStatementRule>(*rule))
        return copyOut(makeStringByJoining(layers->nameList(), ", "_s), length);
    if (auto* property = dynamicDowncast<CSSPropertyRule>(*rule))
        return copyOut(property->name(), length);
    if (auto* keyframes = dynamicDowncast<CSSKeyframesRule>(*rule))
        return copyOut(keyframes->name(), length);
    if (auto* keyframe = dynamicDowncast<CSSKeyframeRule>(*rule))
        return copyOut(keyframe->keyText(), length);
    if (auto* counterStyle = dynamicDowncast<CSSCounterStyleRule>(*rule))
        return copyOut(counterStyle->name(), length);
    if (auto* palette = dynamicDowncast<CSSFontPaletteValuesRule>(*rule))
        return copyOut(palette->name(), length);
    if (auto* container = dynamicDowncast<CSSContainerRule>(*rule))
        return copyOut(container->containerName(), length);
    return nullptr;
}

char* margen_cssstyle_property_rule_syntax(CSSRule* rule, size_t* length)
{
    auto* property = dynamicDowncast<CSSPropertyRule>(*rule);
    return property ? copyOut(property->syntax(), length) : nullptr;
}

int margen_cssstyle_property_rule_inherits(CSSRule* rule, bool* inherits)
{
    auto* property = dynamicDowncast<CSSPropertyRule>(*rule);
    if (!property)
        return notApplicable;
    *inherits = property->inherits();
    return 0;
}

char* margen_cssstyle_property_rule_initial_value(CSSRule* rule, size_t* length)
{
    auto* property = dynamicDowncast<CSSPropertyRule>(*rule);
    return property ? copyOutNullable(property->initialValue(), length) : nullptr;
}

// MARK: Declarations

CSSStyleDeclaration* margen_cssstyle_inline_style(Node* node)
{
    RefPtr element = dynamicDowncast<StyledElement>(node);
    return element ? handOver(&element->cssomStyle()) : nullptr;
}

CSSStyleDeclaration* margen_cssstyle_computed_style(Node* node, const char* pseudoElement, size_t pseudoElementLength)
{
    RefPtr element = dynamicDowncast<Element>(node);
    if (!element)
        return nullptr;
    // As LocalDOMWindow::getComputedStyle() reads its second argument: anything that does not start with a colon means the
    // element itself, and a pseudo-element that does not apply gives an empty block.
    auto pseudo = fromUTF8(pseudoElement, pseudoElementLength);
    if (!pseudo.startsWith(':'))
        return &CSSComputedStyleDeclaration::create(*element, std::nullopt).leakRef();
    auto resolved = Style::resolveComputedPseudoElement(*element, pseudo);
    if (!resolved.element)
        return &CSSComputedStyleDeclaration::createEmpty(*element).leakRef();
    return &CSSComputedStyleDeclaration::create(resolved.element.releaseNonNull(), resolved.identifier).leakRef();
}

CSSStyleDeclaration* margen_cssstyle_declaration_retain(CSSStyleDeclaration* declaration)
{
    return handOver(declaration);
}

void margen_cssstyle_declaration_release(CSSStyleDeclaration* declaration)
{
    if (declaration)
        declaration->deref();
}

char* margen_cssstyle_declaration_css_text(CSSStyleDeclaration* declaration, size_t* length)
{
    if (!declaration)
        return copyOut(emptyString(), length);
    return copyOut(declaration->cssText(), length);
}

int margen_cssstyle_declaration_set_css_text(CSSStyleDeclaration* declaration, const char* text, size_t textLength)
{
    if (!declaration)
        return MARGEN_CSSSTYLE_NOT_APPLICABLE;
    return code(declaration->setCssText(fromUTF8(text, textLength)));
}

unsigned margen_cssstyle_declaration_length(CSSStyleDeclaration* declaration)
{
    if (!declaration)
        return 0;
    return declaration->length();
}

char* margen_cssstyle_declaration_item(CSSStyleDeclaration* declaration, unsigned index, size_t* length)
{
    if (!declaration || index >= declaration->length())
        return nullptr;
    return copyOut(declaration->item(index), length);
}

char* margen_cssstyle_declaration_property_value(CSSStyleDeclaration* declaration, const char* name, size_t nameLength, size_t* length)
{
    if (!declaration)
        return copyOut(emptyString(), length);
    return copyOut(declaration->getPropertyValue(fromUTF8(name, nameLength)), length);
}

char* margen_cssstyle_declaration_property_priority(CSSStyleDeclaration* declaration, const char* name, size_t nameLength, size_t* length)
{
    if (!declaration)
        return copyOut(emptyString(), length);
    return copyOut(declaration->getPropertyPriority(fromUTF8(name, nameLength)), length);
}

int margen_cssstyle_declaration_set_property(CSSStyleDeclaration* declaration, const char* name, size_t nameLength, const char* value, size_t valueLength, const char* priority, size_t priorityLength)
{
    if (!declaration)
        return MARGEN_CSSSTYLE_NOT_APPLICABLE;
    return code(declaration->setProperty(fromUTF8(name, nameLength), fromUTF8(value, valueLength), fromUTF8(priority, priorityLength)));
}

int margen_cssstyle_declaration_remove_property(CSSStyleDeclaration* declaration, const char* name, size_t nameLength, char** removed, size_t* removedLength)
{
    if (!declaration)
        return MARGEN_CSSSTYLE_NOT_APPLICABLE;
    auto result = declaration->removeProperty(fromUTF8(name, nameLength));
    if (result.hasException())
        return errorCode(result.exception().code());
    if (removed)
        *removed = copyOut(result.returnValue(), removedLength);
    return 0;
}

// MARK: Typed computed values

int margen_cssstyle_computed_typed_value(Node* node, const char* name, size_t nameLength, margen_cssstyle_typed_value** values, size_t* count)
{
    *values = nullptr;
    *count = 0;
    RefPtr element = dynamicDowncast<Element>(node);
    if (!element)
        return notApplicable;
    Ref document = element->document();
    auto result = protect(element->computedStyleMap())->get(document.get(), AtomString { fromUTF8(name, nameLength) });
    if (result.hasException())
        return errorCode(result.exception().code());
    auto styleValue = result.releaseReturnValue();
    auto* reified = std::get_if<Ref<CSSStyleValue>>(&styleValue);
    if (!reified)
        return 0;
    TypedValueWriter writer;
    writer.write(protect(reified->get()));
    *values = writer.release(count);
    return 0;
}

void margen_cssstyle_typed_values_free(margen_cssstyle_typed_value* values, size_t count)
{
    for (size_t i = 0; i < count; ++i) {
        std::free(values[i].text);
        std::free(values[i].unit);
    }
    std::free(values);
}

// MARK: matchMedia

MediaQueryList* margen_cssstyle_match_media(Node* documentNode, const char* query, size_t queryLength)
{
    RefPtr document = dynamicDowncast<Document>(documentNode);
    if (!document)
        return nullptr;
    // What LocalDOMWindow::matchMedia() does for a document in a window.
    return protect(document->mediaQueryMatcher())->matchMedia(fromUTF8(query, queryLength)).leakRef();
}

MediaQueryList* margen_cssstyle_media_query_list_retain(MediaQueryList* list)
{
    return handOver(list);
}

void margen_cssstyle_media_query_list_release(MediaQueryList* list)
{
    if (list)
        list->deref();
}

char* margen_cssstyle_media_query_list_media(MediaQueryList* list, size_t* length)
{
    return copyOut(list->media(), length);
}

bool margen_cssstyle_media_query_list_matches(MediaQueryList* list)
{
    return list->matches();
}

MediaChangeListener* margen_cssstyle_media_query_list_add_change_listener(MediaQueryList* list, margen_cssstyle_media_change_callback callback, margen_cssstyle_context_free freeContext, void* context)
{
    Ref listener = MediaChangeListener::create(callback, freeContext, context);
    list->addEventListener(eventNames().changeEvent, listener.copyRef());
    return &listener.leakRef();
}

void margen_cssstyle_media_query_list_remove_change_listener(MediaQueryList* list, MediaChangeListener* listener)
{
    list->removeEventListener(eventNames().changeEvent, *listener, { });
}

void margen_cssstyle_listener_release(MediaChangeListener* listener)
{
    if (listener)
        listener->deref();
}

// MARK: The CSS namespace

bool margen_cssstyle_supports(Node* documentNode, const char* property, size_t propertyLength, const char* value, size_t valueLength)
{
    RefPtr document = dynamicDowncast<Document>(documentNode);
    return document && DOMCSSNamespace::supports(*document, fromUTF8(property, propertyLength), fromUTF8(value, valueLength));
}

bool margen_cssstyle_supports_condition(Node* documentNode, const char* condition, size_t conditionLength)
{
    RefPtr document = dynamicDowncast<Document>(documentNode);
    return document && DOMCSSNamespace::supports(*document, fromUTF8(condition, conditionLength));
}

char* margen_cssstyle_escape(const char* ident, size_t identLength, size_t* length)
{
    return copyOut(DOMCSSNamespace::escape(fromUTF8(ident, identLength)), length);
}

int margen_cssstyle_register_property(Node* documentNode, const char* name, size_t nameLength, const char* syntax, size_t syntaxLength, bool inherits, bool hasInitialValue, const char* initialValue, size_t initialValueLength)
{
    RefPtr document = dynamicDowncast<Document>(documentNode);
    if (!document)
        return notApplicable;
    DOMCSSCustomPropertyDescriptor descriptor;
    descriptor.name = AtomString { fromUTF8(name, nameLength) };
    descriptor.syntax = fromUTF8(syntax, syntaxLength);
    descriptor.inherits = inherits;
    descriptor.initialValue = hasInitialValue ? fromUTF8(initialValue, initialValueLength) : String();
    return code(DOMCSSRegisterCustomProperty::registerProperty(*document, descriptor));
}

} // extern "C"

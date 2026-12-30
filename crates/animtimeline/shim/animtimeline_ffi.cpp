// SPDX-License-Identifier: MIT OR Apache-2.0
// Copyright (c) 2026 Margen contributors
//
// C ABI over WebKit's animation runtime on a document created by the domtree crate and styled by the cssstyle crate:
// the animation layer registration, the host's "update animations and send events" step at a time it gives, the
// animation objects of a document (Web Animations API state and controls), and a recorder of the CSS animation and
// transition events dispatched to a document.
// Nodes and documents are the raw `WebCore::Node*` handles of domtree's C ABI; animations cross as owning
// `WebCore::WebAnimation*` handles (one reference each, released with margen_animtimeline_release). Every function runs on
// the process's engine thread (margen_wtf::engine). Times are in milliseconds, as the Web Animations API reports them.
#include "config.h"
#include "AnimationRenderServices.h"
#include "AnimationTimelinesController.h"
#include "CSSAnimation.h"
#include "CSSAnimationEvent.h"
#include "CSSTransition.h"
#include "CSSTransitionEvent.h"
#include "ContainerNodeInlines.h"
#include "DOMLayerRegistry.h"
#include "DOMStyleLayer.h"
#include "DOMException.h"
#include "Document.h"
#include "DocumentAnimationExtension.h"
#include "DocumentTimeline.h"
#include "Element.h"
#include "ElementInlines.h"
#include "EventListener.h"
#include "EventNames.h"
#include "ExceptionOr.h"
#include "ComputedEffectTiming.h"
#include "CSSPropertyNames.h"
#include "CSSUnitValue.h"
#include "GetAnimationsOptions.h"
#include "KeyframeEffect.h"
#include "OptionalEffectTiming.h"
#include "ScrollTimeline.h"
#include "StyleComputedStyle+GettersInlines.h"
#include "TimelineRangeValue.h"
#include "ViewTimeline.h"
#include "WebAnimation.h"
#include "WebAnimationTimePrecision.h"
#include <array>
#include <algorithm>
#include <cmath>
#include <initializer_list>
#include <limits>
#include <cstdint>
#include <cstdlib>
#include <cstring>
#include <span>
#include <wtf/NeverDestroyed.h>
#include <wtf/text/MakeString.h>
#include <wtf/text/WTFString.h>

// The handles of margen/animtimeline.h and margen/domtree.h are these engine objects (the recorder is defined below).
namespace {
class AnimationEventRecorder;
}
#define MARGEN_DOMTREE_HANDLE_TYPES
typedef WebCore::Node margen_dom_node;
#define MARGEN_ANIMTIMELINE_HANDLE_TYPES
typedef WebCore::WebAnimation margen_animtimeline_animation;
typedef AnimationEventRecorder margen_animtimeline_recorder;
typedef WebCore::AnimationTimeline margen_animtimeline_timeline;
#include <margen/animtimeline.h>

// Every C function defined here is declared in margen/animtimeline.h, which the compiler checks it against.
#pragma clang diagnostic error "-Wmissing-prototypes"

using namespace WebCore;

namespace {

char* copyOut(const String& string, size_t* length)
{
    auto utf8 = string.utf8();
    auto size = utf8.length();
    auto* out = static_cast<char*>(std::malloc(size + 1));
    std::memcpy(out, utf8.data(), size);
    out[size] = 0;
    *length = size;
    return out;
}

Document* documentOf(Node* documentNode)
{
    return dynamicDowncast<Document>(documentNode);
}

String fromUTF8(const char* characters, size_t length)
{
    return length ? String::fromUTF8(std::span { reinterpret_cast<const char8_t*>(characters), length }) : emptyString();
}

int exceptionCode(const ExceptionOr<void>& result)
{
    return result.hasException() ? static_cast<int>(result.exception().code()) + 1 : 0;
}

// The ABI's enumerations (documented on margen_animtimeline_timing) against WebKit's.
FillMode fillMode(int value)
{
    switch (value) {
    case 1:
        return FillMode::None;
    case 2:
        return FillMode::Forwards;
    case 3:
        return FillMode::Backwards;
    case 4:
        return FillMode::Both;
    default:
        return FillMode::Auto;
    }
}

int fillModeValue(FillMode mode)
{
    switch (mode) {
    case FillMode::Auto:
        return 0;
    case FillMode::None:
        return 1;
    case FillMode::Forwards:
        return 2;
    case FillMode::Backwards:
        return 3;
    case FillMode::Both:
        return 4;
    }
    return 0;
}

PlaybackDirection playbackDirection(int value)
{
    switch (value) {
    case 1:
        return PlaybackDirection::Reverse;
    case 2:
        return PlaybackDirection::Alternate;
    case 3:
        return PlaybackDirection::AlternateReverse;
    default:
        return PlaybackDirection::Normal;
    }
}

int playbackDirectionValue(PlaybackDirection direction)
{
    switch (direction) {
    case PlaybackDirection::Normal:
        return 0;
    case PlaybackDirection::Reverse:
        return 1;
    case PlaybackDirection::Alternate:
        return 2;
    case PlaybackDirection::AlternateReverse:
        return 3;
    }
    return 0;
}

CompositeOperationOrAuto compositeOperationOrAuto(int value)
{
    switch (value) {
    case 1:
        return CompositeOperationOrAuto::Replace;
    case 2:
        return CompositeOperationOrAuto::Add;
    case 3:
        return CompositeOperationOrAuto::Accumulate;
    default:
        return CompositeOperationOrAuto::Auto;
    }
}

int compositeOperationOrAutoValue(CompositeOperationOrAuto composite)
{
    switch (composite) {
    case CompositeOperationOrAuto::Auto:
        return 0;
    case CompositeOperationOrAuto::Replace:
        return 1;
    case CompositeOperationOrAuto::Add:
        return 2;
    case CompositeOperationOrAuto::Accumulate:
        return 3;
    }
    return 0;
}

double milliseconds(const std::optional<WebAnimationTime>& time, int* resolved)
{
    if (!time || !time->time()) {
        *resolved = 0;
        return 0;
    }
    *resolved = 1;
    // What script reads: milliseconds, at the microsecond precision of the API.
    return secondsToWebAnimationsAPITime(*time->time());
}

margen_animtimeline_time timeForHost(const std::optional<WebAnimationTime>& time)
{
    if (!time)
        return { MARGEN_ANIMTIMELINE_TIME_UNRESOLVED, 0 };
    if (auto percentage = time->percentage())
        return { MARGEN_ANIMTIMELINE_TIME_PERCENT, *percentage };
    int resolved;
    return { MARGEN_ANIMTIMELINE_TIME_MILLISECONDS, milliseconds(time, &resolved) };
}

std::optional<WebAnimationTime> timeFromHost(margen_animtimeline_time time)
{
    switch (time.unit) {
    case MARGEN_ANIMTIMELINE_TIME_MILLISECONDS:
        return WebAnimationTime::fromMilliseconds(time.value);
    case MARGEN_ANIMTIMELINE_TIME_PERCENT:
        return WebAnimationTime::fromPercentage(time.value);
    default:
        return std::nullopt;
    }
}

std::optional<ScrollAxis> scrollAxis(int value)
{
    switch (value) {
    case 0:
        return ScrollAxis::Block;
    case 1:
        return ScrollAxis::Inline;
    case 2:
        return ScrollAxis::X;
    case 3:
        return ScrollAxis::Y;
    }
    return std::nullopt;
}

Node* leakNode(Node* node)
{
    return node ? &Ref { *node }.leakRef() : nullptr;
}

ExceptionOr<void> setRange(WebAnimation& animation, bool isEnd, const char* text, size_t length)
{
    auto range = fromUTF8(text, length);
    return isEnd ? animation.setBindingsRangeEnd(WTF::move(range)) : animation.setBindingsRangeStart(WTF::move(range));
}

// The events of CSS animations and CSS transitions dispatched to a document (they bubble to it from their targets), in
// dispatch order.
class AnimationEventRecorder final : public EventListener {
public:
    struct Record {
        String type;
        RefPtr<Node> target;
        String name;
        double elapsedTime;
        String pseudoElement;
    };

    static Ref<AnimationEventRecorder> create(Document& document) { return adoptRef(*new AnimationEventRecorder(document)); }

    static std::span<const AtomString> types()
    {
        static NeverDestroyed<std::array<AtomString, 8>> types = std::array<AtomString, 8> {
            eventNames().animationstartEvent,
            eventNames().animationiterationEvent,
            eventNames().animationendEvent,
            eventNames().animationcancelEvent,
            eventNames().transitionrunEvent,
            eventNames().transitionstartEvent,
            eventNames().transitionendEvent,
            eventNames().transitioncancelEvent,
        };
        return types.get();
    }

    void attach()
    {
        for (auto& type : types())
            m_document->addEventListener(type, *this, { });
    }

    void detach()
    {
        RefPtr document = m_document.get();
        if (!document)
            return;
        for (auto& type : types())
            document->removeEventListener(type, *this, { });
    }

    Vector<Record> take() { return std::exchange(m_records, { }); }

private:
    explicit AnimationEventRecorder(Document& document)
        : EventListener(CPPEventListenerType)
        , m_document(document)
    {
    }

    void handleEvent(ScriptExecutionContext&, Event& event) final
    {
        Record record { event.type(), dynamicDowncast<Node>(event.target()), { }, 0, { } };
        if (auto* animationEvent = dynamicDowncast<CSSAnimationEvent>(event)) {
            record.name = animationEvent->animationName();
            record.elapsedTime = animationEvent->elapsedTime();
            record.pseudoElement = animationEvent->pseudoElement();
        } else if (auto* transitionEvent = dynamicDowncast<CSSTransitionEvent>(event)) {
            record.name = transitionEvent->propertyName();
            record.elapsedTime = transitionEvent->elapsedTime();
            record.pseudoElement = transitionEvent->pseudoElement();
        } else
            return;
        m_records.append(WTF::move(record));
    }

    WeakPtr<Document, WeakPtrImplWithEventTargetData> m_document;
    Vector<Record> m_records;
};

} // namespace

extern "C" {

// Registers the animation layer with the DOM layer registry: documents then have a timeline, elements keep their
// animations, and style that is resolved when it is read runs the animation steps of a style change event. Called once,
// by the Rust side's ANIMATION_LAYER initializer on the engine thread, after the style layer. The integrated engine
// registers the same layer (registerEngineDOMLayers()).
void margen_animtimeline_register_layer()
{
    registerAnimationLayer();
}

// The host's rendering update step for a document without a window, at `time` milliseconds since the document's time
// origin: the timelines move to that time, the animations made ready since the last step start, every animation is
// updated and the pending animation events are dispatched; then the document's style is resolved, which starts and
// stops CSS animations and transitions for the style changes made since. Returns 0, or 1 when `documentNode` is not a
// document or the document has a window (its clock drives it).
int margen_animtimeline_update(Node* documentNode, double time)
{
    RefPtr document = documentOf(documentNode);
    if (!document || document->windowServices())
        return 1;
    DocumentAnimationExtension::updateFromHost(*document, ReducedResolutionSeconds::fromSeconds(Seconds::fromMilliseconds(time)));
    return 0;
}

// Whether style computed for the document runs its CSS animations and transitions (1, the default) or leaves them as
// computed values (0). For a window that does not run animations; set it before the first style is computed.
void margen_animtimeline_set_runs_animations(Node* documentNode, int runs)
{
    if (RefPtr document = documentOf(documentNode))
        DocumentAnimationExtension::setRunsAnimations(*document, runs);
}

// Whether a layout of the document is kept between its uses (1) or not (0, the default). It says that an animated value
// has to be seen as a change of the document's styles, so that the layout is made again.
void margen_animtimeline_set_keeps_layout(Node* documentNode, int keeps)
{
    if (RefPtr document = documentOf(documentNode))
        DocumentAnimationExtension::setKeepsLayout(*document, keeps);
}

// How many style rules and inline styles were searched for the name of a transition, an animation or a timeline. For tests that
// count the work of reading a style.
uint64_t margen_animtimeline_searched_styles(Node* documentNode)
{
    RefPtr document = documentOf(documentNode);
    return document ? DocumentAnimationExtension::searchedStyleCount(*document) : 0;
}

// Whether the document's animations need another update step: some are running or have events to send. 0 or 1.
int margen_animtimeline_needs_update(Node* documentNode)
{
    RefPtr document = documentOf(documentNode);
    if (!document)
        return 0;
    CheckedPtr controller = DocumentAnimationExtension::timelinesController(*document);
    return controller && controller->needsUpdateFromHost();
}

// When the document's animations need the next update, in milliseconds after the last one: 1 and the delay (0 for the next frame), or
// 0 when only a change of the document or its geometry can make one necessary.
int margen_animtimeline_next_update(Node* documentNode, double* delay)
{
    *delay = 0;
    RefPtr document = documentOf(documentNode);
    CheckedPtr controller = document ? DocumentAnimationExtension::timelinesController(*document) : nullptr;
    auto time = controller ? controller->timeToNextUpdateFromHost() : std::nullopt;
    if (!time)
        return 0;
    *delay = time->milliseconds();
    return 1;
}

// document.timeline.currentTime: sets *resolved to 1 and returns it, or sets *resolved to 0 before the first update.
double margen_animtimeline_timeline_current_time(Node* documentNode, int* resolved)
{
    RefPtr document = documentOf(documentNode);
    if (!document) {
        *resolved = 0;
        return 0;
    }
    return milliseconds(protect(document->timeline())->currentTime(), resolved);
}

// The animations of a document (document.getAnimations()) or an element (element.getAnimations()), in composite order,
// after the document's style is resolved. Stores an array of owning handles in *out (free it with margen_animtimeline_list_free()) and
// returns its length.
size_t margen_animtimeline_list(Node* node, WebAnimation*** out)
{
    *out = nullptr;
    Vector<Ref<WebAnimation>> animations;
    if (RefPtr document = documentOf(node)) {
        DocumentAnimationExtension::resolveStyle(*document);
        animations = document->getAnimations();
    } else if (RefPtr element = dynamicDowncast<Element>(node)) {
        DocumentAnimationExtension::resolveStyle(protect(element->document()));
        animations = element->getAnimations({ });
    }
    if (animations.isEmpty())
        return 0;
    auto** array = static_cast<WebAnimation**>(std::malloc(animations.size() * sizeof(WebAnimation*)));
    for (size_t i = 0; i < animations.size(); ++i)
        array[i] = &animations[i].copyRef().leakRef();
    *out = array;
    return animations.size();
}

void margen_animtimeline_release(WebAnimation* animation)
{
    if (animation)
        animation->deref();
}

// 0: an animation made by script (Web Animations API), 1: a CSS animation, 2: a CSS transition. *name is the
// animation's name, the transitioned property, or the animation's id (UTF-8; free it with margen_animtimeline_string_free()).
int margen_animtimeline_kind(WebAnimation* handle, char** name, size_t* nameLength)
{
    auto& animation = *handle;
    if (auto* cssAnimation = dynamicDowncast<CSSAnimation>(animation)) {
        *name = copyOut(cssAnimation->animationName(), nameLength);
        return 1;
    }
    if (auto* cssTransition = dynamicDowncast<CSSTransition>(animation)) {
        *name = copyOut(cssTransition->transitionProperty(), nameLength);
        return 2;
    }
    *name = copyOut(animation.id(), nameLength);
    return 0;
}

// The target element of the animation's keyframe effect, as an owning node handle, or null.
Node* margen_animtimeline_target(WebAnimation* handle)
{
    auto& animation = *handle;
    RefPtr effect = animation.keyframeEffect();
    RefPtr target = effect ? effect->target() : nullptr;
    return target ? &Ref<Node> { *target }.leakRef() : nullptr;
}

// animation.playState: 0 idle, 1 running, 2 paused, 3 finished.
int margen_animtimeline_play_state(WebAnimation* handle)
{
    switch (handle->bindingsPlayState()) {
    case WebAnimation::PlayState::Idle:
        return 0;
    case WebAnimation::PlayState::Running:
        return 1;
    case WebAnimation::PlayState::Paused:
        return 2;
    case WebAnimation::PlayState::Finished:
        return 3;
    }
    return 0;
}

// animation.pending: 0 or 1.
int margen_animtimeline_pending(WebAnimation* handle)
{
    return handle->bindingsPending();
}

// animation.currentTime and animation.startTime: *resolved is 0 when the time is unresolved (null).
double margen_animtimeline_current_time(WebAnimation* handle, int* resolved)
{
    return milliseconds(handle->bindingsCurrentTime(), resolved);
}

double margen_animtimeline_start_time(WebAnimation* handle, int* resolved)
{
    return milliseconds(handle->bindingsStartTime(), resolved);
}

double margen_animtimeline_playback_rate(WebAnimation* handle)
{
    return handle->playbackRate();
}

// animation.play(), animation.pause(), animation.cancel(), animation.finish() and setting animation.currentTime. Return 0, or
// the WebKit ExceptionCode + 1 of the exception the call throws.
int margen_animtimeline_play(WebAnimation* handle)
{
    auto result = handle->bindingsPlay();
    return result.hasException() ? static_cast<int>(result.exception().code()) + 1 : 0;
}

int margen_animtimeline_pause(WebAnimation* handle)
{
    auto result = handle->bindingsPause();
    return result.hasException() ? static_cast<int>(result.exception().code()) + 1 : 0;
}

int margen_animtimeline_cancel(WebAnimation* handle)
{
    handle->cancel();
    return 0;
}

int margen_animtimeline_finish(WebAnimation* handle)
{
    auto result = handle->finish();
    return result.hasException() ? static_cast<int>(result.exception().code()) + 1 : 0;
}

int margen_animtimeline_set_current_time(WebAnimation* handle, double time)
{
    auto result = handle->setBindingsCurrentTime(WebAnimationTime::fromMilliseconds(time));
    return result.hasException() ? static_cast<int>(result.exception().code()) + 1 : 0;
}

// Starts recording the CSS animation and transition events dispatched to a document. Returns the recorder (free it with
// margen_animtimeline_recorder_free, which stops recording), or null when `documentNode` is not a document.
AnimationEventRecorder* margen_animtimeline_recorder_new(Node* documentNode)
{
    RefPtr document = documentOf(documentNode);
    if (!document)
        return nullptr;
    Ref recorder = AnimationEventRecorder::create(*document);
    recorder->attach();
    return &recorder.leakRef();
}

void margen_animtimeline_recorder_free(AnimationEventRecorder* handle)
{
    Ref recorder = adoptRef(*handle);
    recorder->detach();
}

// The events recorded since the last call: stores an array in *out and returns its length. Free the array with
// margen_animtimeline_events_free() and each of its strings with margen_animtimeline_string_free().
size_t margen_animtimeline_recorder_take(AnimationEventRecorder* handle, margen_animtimeline_event** out)
{
    auto records = handle->take();
    *out = nullptr;
    if (records.isEmpty())
        return 0;
    auto* array = static_cast<margen_animtimeline_event*>(std::malloc(records.size() * sizeof(margen_animtimeline_event)));
    for (size_t i = 0; i < records.size(); ++i) {
        auto& record = records[i];
        auto& event = array[i];
        event.event_type = copyOut(record.type, &event.event_type_len);
        event.target = record.target ? &record.target.releaseNonNull().leakRef() : nullptr;
        event.name = copyOut(record.name, &event.name_len);
        event.elapsed_time = record.elapsedTime;
        event.pseudo_element = copyOut(record.pseudoElement, &event.pseudo_element_len);
    }
    *out = array;
    return records.size();
}

// ---------------------------------------------------------------------------------------------------------------------
// Animations made by the host: Element.animate(), new KeyframeEffect() and new Animation() with the arguments the host
// gives instead of a script's objects.

static Vector<KeyframeEffect::HostKeyframe> hostKeyframes(const margen_animtimeline_keyframe* keyframes, size_t count)
{
    Vector<KeyframeEffect::HostKeyframe> result;
    result.reserveInitialCapacity(count);
    for (size_t i = 0; i < count; ++i) {
        auto& keyframe = keyframes[i];
        KeyframeEffect::HostKeyframe host;
        if (keyframe.has_offset && keyframe.range_len)
            host.offset = makeString(fromUTF8(keyframe.range, keyframe.range_len), ' ', keyframe.offset * 100, '%');
        else if (keyframe.has_offset)
            host.offset = keyframe.offset;
        // The ABI has no "not given" for the easing: an empty one is no easing (linear), where the engine reads an empty string
        // as one that was given and does not parse.
        if (keyframe.easing_len)
            host.easing = fromUTF8(keyframe.easing, keyframe.easing_len);
        host.composite = compositeOperationOrAuto(keyframe.composite);
        for (size_t j = 0; j < keyframe.property_count; ++j) {
            auto& property = keyframe.properties[j];
            host.properties.append({ fromUTF8(property.name, property.name_len), fromUTF8(property.value, property.value_len) });
        }
        result.append(WTF::move(host));
    }
    return result;
}

static OptionalEffectTiming optionalEffectTiming(const margen_animtimeline_timing& timing)
{
    OptionalEffectTiming result;
    if (timing.present & 1)
        result.delay = timing.delay;
    if (timing.present & 2)
        result.endDelay = timing.end_delay;
    if (timing.present & 4)
        result.fill = fillMode(timing.fill);
    if (timing.present & 8)
        result.iterationStart = timing.iteration_start;
    if (timing.present & 16)
        result.iterations = timing.iterations;
    if (timing.present & 32)
        result.duration = Variant<double, String> { timing.duration };
    else if (timing.present & 64)
        result.duration = Variant<double, String> { String { autoAtom() } };
    if (timing.present & 128)
        result.direction = playbackDirection(timing.direction);
    if (timing.present & 256)
        result.easing = fromUTF8(timing.easing, timing.easing_len);
    return result;
}

// Whether the enumeration values of a timing are members of their enumerations: the ABI's integers can hold values that the engine's
// enums cannot. (The engine itself refuses the numbers the web refuses, bindingsUpdateTiming().)
static bool timingConvertsToEngineTypes(const margen_animtimeline_timing& timing)
{
    if ((timing.present & 4) && (timing.fill < 0 || timing.fill > 4))
        return false;
    if ((timing.present & 128) && (timing.direction < 0 || timing.direction > 3))
        return false;
    return true;
}

static bool keyframesConvertToBindingTypes(const margen_animtimeline_keyframe* keyframes, size_t count)
{
    for (size_t i = 0; i < count; ++i) {
        if (keyframes[i].composite < 0 || keyframes[i].composite > 3)
            return false;
    }
    return true;
}

// A keyframe effect for `element`, with the request's keyframes, timing and composite operation, and an animation of it on the
// document's timeline. Stores the animation as an owning handle in *out. Returns 0, or the WebKit ExceptionCode + 1 of the
// exception the web call would throw (a TypeError for bad keyframes or timing, a SyntaxError for a pseudo-element
// selector that does not parse).
int margen_animtimeline_animate(Node* elementNode, const margen_animtimeline_animate_request* request, WebAnimation** out)
{
    *out = nullptr;
    RefPtr element = dynamicDowncast<Element>(elementNode);
    if (!element)
        return static_cast<int>(ExceptionCode::TypeError) + 1;
    Ref document = element->document();

    if (!timingConvertsToEngineTypes(request->timing) || !keyframesConvertToBindingTypes(request->keyframes, request->keyframe_count)
        || request->composite < 0 || request->composite > 2)
        return static_cast<int>(ExceptionCode::TypeError) + 1;

    Ref effect = KeyframeEffect::create(*element, std::nullopt);
    if (auto pseudoElement = fromUTF8(request->pseudo_element, request->pseudo_element_len); !pseudoElement.isEmpty()) {
        if (auto result = effect->setPseudoElement(pseudoElement); result.hasException())
            return exceptionCode(result);
    }
    if (auto result = effect->setKeyframesFromHost(document, hostKeyframes(request->keyframes, request->keyframe_count)); result.hasException())
        return exceptionCode(result);
    if (auto result = effect->bindingsUpdateTiming(document, optionalEffectTiming(request->timing)); result.hasException())
        return exceptionCode(result);
    switch (request->composite) {
    case 1:
        effect->setBindingsComposite(CompositeOperation::Add);
        break;
    case 2:
        effect->setBindingsComposite(CompositeOperation::Accumulate);
        break;
    default:
        break;
    }

    // The animation is created in the document's rendering context: unless the request says otherwise, its timeline is the
    // document's, which the host's updates move.
    DocumentAnimationExtension::ensureTimelinesController(document);
    Ref animation = WebAnimation::create(document, effect.ptr());
    animation->setId(fromUTF8(request->id, request->id_len));
    if (request->has_timeline)
        animation->setTimeline(request->timeline);
    if (request->range_start) {
        if (auto result = setRange(animation, false, request->range_start, request->range_start_len); result.hasException())
            return exceptionCode(result);
    }
    if (request->range_end) {
        if (auto result = setRange(animation, true, request->range_end, request->range_end_len); result.hasException())
            return exceptionCode(result);
    }
    if (request->play) {
        if (auto result = animation->play(); result.hasException())
            return exceptionCode(result);
    }
    *out = &animation.leakRef();
    return 0;
}

// The web's name of an exception code (`code` is the WebKit ExceptionCode, as the Rust side holds it): "TypeError",
// "InvalidStateError"... A static string. The DOM's table has the DOMExceptions only; the simple exceptions of Web IDL
// (TypeError, RangeError), which script engines make their own errors of, are named here.
const char* margen_animtimeline_exception_name(int code)
{
    auto exceptionCode = static_cast<ExceptionCode>(code);
    if (exceptionCode == ExceptionCode::TypeError)
        return "TypeError";
    if (exceptionCode == ExceptionCode::RangeError)
        return "RangeError";
    auto name = DOMException::name(exceptionCode);
    return name.characters() ? name.characters() : "Error";
}

// animation.id and its setter. The id is malloc'd UTF-8.
void margen_animtimeline_id(WebAnimation* handle, char** id, size_t* length)
{
    *id = copyOut(handle->id(), length);
}

void margen_animtimeline_set_id(WebAnimation* handle, const char* id, size_t length)
{
    handle->setId(fromUTF8(id, length));
}

static void copyEffectTiming(const EffectTiming& timing, margen_animtimeline_timing_values& out)
{
    out.delay = timing.delay;
    out.end_delay = timing.endDelay;
    out.fill = fillModeValue(timing.fill);
    out.iteration_start = timing.iterationStart;
    out.iterations = timing.iterations;
    out.duration_auto = out.duration_percent = 0;
    out.duration = std::nan("");
    WTF::switchOn(timing.duration,
        [&](double duration) { out.duration = duration; },
        [&](const Ref<CSSNumericValue>& duration) {
            // The engine gives the computed duration of an effect on a scroll or view timeline as a percentage.
            if (RefPtr percentage = dynamicDowncast<CSSUnitValue>(duration)) {
                out.duration_percent = 1;
                out.duration = percentage->value();
            }
        },
        [&](const String&) { out.duration_auto = 1; });
    out.direction = playbackDirectionValue(timing.direction);
    out.easing = copyOut(timing.easing, &out.easing_len);
    out.start_time = out.end_time = out.active_duration = out.local_time = out.progress = out.current_iteration = 0;
    out.in_percent = out.local_time_resolved = out.progress_resolved = out.current_iteration_resolved = 0;
}

// effect.getTiming() (specified) or effect.getComputedTiming() (computed). Returns 1 for an animation without an effect.
int margen_animtimeline_effect_timing(WebAnimation* handle, int computed, margen_animtimeline_timing_values* out)
{
    RefPtr effect = handle->effect();
    if (!effect)
        return 1;
    if (!computed) {
        copyEffectTiming(effect->getBindingsTiming(), *out);
        return 0;
    }
    auto timing = effect->getBindingsComputedTiming();
    copyEffectTiming(timing, *out);
    // Milliseconds, or the percentage of a scroll or view timeline: the times of an effect are all of one kind.
    auto value = [](const std::optional<WebAnimationTime>& time) {
        auto result = timeForHost(time);
        return result.value;
    };
    out->in_percent = !!timing.endTime.percentage();
    out->start_time = value(timing.startTime);
    out->end_time = value(timing.endTime);
    out->active_duration = value(timing.activeDuration);
    out->local_time = value(timing.localTime);
    out->local_time_resolved = !!timing.localTime;
    if (timing.progress) {
        out->progress_resolved = 1;
        out->progress = *timing.progress;
    }
    if (timing.currentIteration) {
        out->current_iteration_resolved = 1;
        out->current_iteration = *timing.currentIteration;
    }
    return 0;
}

// effect.updateTiming(timing). Returns 0 or the exception code + 1 (an InvalidStateError for an animation without an effect).
int margen_animtimeline_update_timing(WebAnimation* handle, const margen_animtimeline_timing* timing)
{
    RefPtr effect = handle->keyframeEffect();
    RefPtr document = effect ? effect->document() : nullptr;
    if (!document)
        return static_cast<int>(ExceptionCode::InvalidStateError) + 1;
    if (!timingConvertsToEngineTypes(*timing))
        return static_cast<int>(ExceptionCode::TypeError) + 1;
    return exceptionCode(effect->bindingsUpdateTiming(*document, optionalEffectTiming(*timing)));
}

// effect.getKeyframes(): stores a malloc'd array in *out and returns its length. The properties of a keyframe are in no
// particular order.
size_t margen_animtimeline_keyframes(WebAnimation* handle, margen_animtimeline_computed_keyframe** out)
{
    *out = nullptr;
    RefPtr effect = handle->keyframeEffect();
    if (!effect)
        return 0;
    auto keyframes = effect->getKeyframes();
    if (keyframes.isEmpty())
        return 0;
    auto* array = static_cast<margen_animtimeline_computed_keyframe*>(std::malloc(keyframes.size() * sizeof(margen_animtimeline_computed_keyframe)));
    for (size_t i = 0; i < keyframes.size(); ++i) {
        auto& keyframe = keyframes[i];
        auto& result = array[i];
        result.has_offset = !std::holds_alternative<std::nullptr_t>(keyframe.offset);
        result.offset = 0;
        String rangeName;
        if (auto* offset = std::get_if<double>(&keyframe.offset))
            result.offset = *offset;
        else if (auto* range = std::get_if<TimelineRangeOffset>(&keyframe.offset)) {
            rangeName = range->rangeName;
            if (RefPtr percentage = dynamicDowncast<CSSUnitValue>(range->offset))
                result.offset = percentage->value() / 100;
        }
        result.range = copyOut(rangeName, &result.range_len);
        result.computed_offset = keyframe.computedOffset;
        result.easing = copyOut(keyframe.easing, &result.easing_len);
        result.composite = compositeOperationOrAutoValue(keyframe.composite);
        result.property_count = keyframe.styleStrings.size() + keyframe.customStyleStrings.size();
        result.properties = static_cast<margen_animtimeline_keyframe_property*>(std::malloc((result.property_count + 1) * sizeof(margen_animtimeline_keyframe_property)));
        size_t next = 0;
        auto put = [&](const String& name, const String& value) {
            auto& property = result.properties[next++];
            property.name = copyOut(name, &property.name_len);
            property.value = copyOut(value, &property.value_len);
        };
        for (auto& [id, value] : keyframe.styleStrings)
            put(nameString(id), value);
        for (auto& [name, value] : keyframe.customStyleStrings)
            put(name, value);
    }
    *out = array;
    return keyframes.size();
}

// effect.setKeyframes(keyframes). Returns 0 or the exception code + 1.
int margen_animtimeline_set_keyframes(WebAnimation* handle, const margen_animtimeline_keyframe* keyframes, size_t count)
{
    RefPtr effect = handle->keyframeEffect();
    if (!effect)
        return static_cast<int>(ExceptionCode::InvalidStateError) + 1;
    RefPtr<Document> document = effect->document();
    if (!document)
        return static_cast<int>(ExceptionCode::InvalidStateError) + 1;
    if (!keyframesConvertToBindingTypes(keyframes, count))
        return static_cast<int>(ExceptionCode::TypeError) + 1;
    return exceptionCode(effect->setKeyframesFromHost(*document, hostKeyframes(keyframes, count)));
}

// animation.playbackRate = rate, animation.updatePlaybackRate(rate), animation.reverse().
// The web's bindings refuse a rate that is NaN or infinite, before the engine sees it.
int margen_animtimeline_set_playback_rate(WebAnimation* handle, double rate)
{
    if (!std::isfinite(rate))
        return static_cast<int>(ExceptionCode::TypeError) + 1;
    handle->setPlaybackRate(rate);
    return 0;
}

int margen_animtimeline_update_playback_rate(WebAnimation* handle, double rate)
{
    if (!std::isfinite(rate))
        return static_cast<int>(ExceptionCode::TypeError) + 1;
    handle->updatePlaybackRate(rate);
    return 0;
}

int margen_animtimeline_reverse(WebAnimation* handle)
{
    return exceptionCode(handle->bindingsReverse());
}

// animation.startTime = time; `resolved` 0 sets it to null.
int margen_animtimeline_set_start_time(WebAnimation* handle, double time, int resolved)
{
    std::optional<WebAnimationTime> startTime;
    if (resolved)
        startTime = WebAnimationTime::fromMilliseconds(time);
    return exceptionCode(handle->setBindingsStartTime(startTime));
}

// animation.replaceState: 0 active, 1 removed, 2 persisted. animation.persist(). animation.commitStyles().
int margen_animtimeline_replace_state(WebAnimation* handle)
{
    switch (handle->replaceState()) {
    case WebAnimation::ReplaceState::Active:
        return 0;
    case WebAnimation::ReplaceState::Removed:
        return 1;
    case WebAnimation::ReplaceState::Persisted:
        return 2;
    }
    return 0;
}

void margen_animtimeline_persist(WebAnimation* handle)
{
    handle->persist();
}

int margen_animtimeline_commit_styles(WebAnimation* handle)
{
    return exceptionCode(handle->commitStyles());
}

// ---- Timelines, and what an animation has of them ----

// document.timeline (`origin_time` null) or new DocumentTimeline({ originTime }). Like the functions below that make a timeline, it
// stores an owning handle in *out and returns 0, or the exception code + 1.
int margen_animtimeline_document_timeline(Node* documentNode, const double* originTime, AnimationTimeline** out)
{
    *out = nullptr;
    RefPtr document = documentOf(documentNode);
    if (!document || (originTime && !std::isfinite(*originTime)))
        return static_cast<int>(ExceptionCode::TypeError) + 1;
    if (originTime)
        *out = &DocumentTimeline::create(*document, DocumentTimelineOptions { *originTime }).leakRef();
    else
        *out = &Ref { DocumentAnimationExtension::timeline(*document) }.leakRef();
    return 0;
}

// new ScrollTimeline({ source, axis }). A document stands for its scrolling element, which is what the web takes without a source.
int margen_animtimeline_scroll_timeline(Node* source, int axis, AnimationTimeline** out)
{
    *out = nullptr;
    auto scrollTimelineAxis = scrollAxis(axis);
    RefPtr element = dynamicDowncast<Element>(source);
    if (!scrollTimelineAxis || (!element && !documentOf(source)))
        return static_cast<int>(ExceptionCode::TypeError) + 1;
    ScrollTimelineOptions options;
    if (element)
        options.source = element;
    options.axis = *scrollTimelineAxis;
    *out = &ScrollTimeline::create(protect(source->document()), WTF::move(options)).leakRef();
    return 0;
}

// new ViewTimeline({ subject, axis, inset }), with the inset as CSS text.
int margen_animtimeline_view_timeline(Node* subject, int axis, const char* inset, size_t insetLength, AnimationTimeline** out)
{
    *out = nullptr;
    auto viewTimelineAxis = scrollAxis(axis);
    RefPtr element = dynamicDowncast<Element>(subject);
    if (!viewTimelineAxis || !element)
        return static_cast<int>(ExceptionCode::TypeError) + 1;
    auto timeline = ViewTimeline::create(protect(element->document()), ViewTimelineOptions { element, *viewTimelineAxis, fromUTF8(inset, insetLength) });
    if (timeline.hasException())
        return static_cast<int>(timeline.exception().code()) + 1;
    *out = &timeline.releaseReturnValue().leakRef();
    return 0;
}

void margen_animtimeline_timeline_retain(AnimationTimeline* handle)
{
    handle->ref();
}

void margen_animtimeline_timeline_release(AnimationTimeline* handle)
{
    handle->deref();
}

// 0 a document timeline, 1 a scroll timeline, 2 a view timeline.
int margen_animtimeline_timeline_kind(AnimationTimeline* handle)
{
    return handle->isViewTimeline() ? 2 : handle->isScrollTimeline() ? 1 : 0;
}

// The axis of a scroll or view timeline: 0 block, 1 inline, 2 x, 3 y. -1 for a document timeline.
int margen_animtimeline_timeline_axis(AnimationTimeline* handle)
{
    RefPtr timeline = dynamicDowncast<ScrollTimeline>(handle);
    if (!timeline)
        return -1;
    switch (timeline->axis()) {
    case ScrollAxis::Block:
        return 0;
    case ScrollAxis::Inline:
        return 1;
    case ScrollAxis::X:
        return 2;
    case ScrollAxis::Y:
        return 3;
    }
    return -1;
}

// The scroll container a scroll or view timeline follows, and the subject of a view timeline: owning node handles, or null.
Node* margen_animtimeline_timeline_source(AnimationTimeline* handle)
{
    RefPtr timeline = dynamicDowncast<ScrollTimeline>(handle);
    return timeline ? leakNode(timeline->bindingsSource().get()) : nullptr;
}

Node* margen_animtimeline_timeline_subject(AnimationTimeline* handle)
{
    RefPtr timeline = dynamicDowncast<ViewTimeline>(handle);
    return timeline ? leakNode(const_cast<Element*>(timeline->subject())) : nullptr;
}

// timeline.currentTime: milliseconds of a document timeline, a percentage of the others.
void margen_animtimeline_timeline_time(AnimationTimeline* handle, margen_animtimeline_time* out)
{
    *out = timeForHost(handle->currentTime());
}

// The scroll offsets, in pixels, where the range of a view timeline starts and ends (startOffset and endOffset). Returns 0 for
// another timeline, and for one that is inactive.
int margen_animtimeline_timeline_offsets(AnimationTimeline* handle, double* start, double* end)
{
    *start = *end = 0;
    RefPtr timeline = dynamicDowncast<ViewTimeline>(handle);
    if (!timeline || !timeline->currentTime())
        return 0;
    auto pixels = [](Ref<CSSNumericValue>&& value) {
        RefPtr unitValue = dynamicDowncast<CSSUnitValue>(value);
        return unitValue ? unitValue->value() : 0;
    };
    *start = pixels(timeline->startOffset());
    *end = pixels(timeline->endOffset());
    return 1;
}

// animation.timeline: an owning handle, or null for an animation without one. The setter takes null too.
AnimationTimeline* margen_animtimeline_timeline_of(WebAnimation* handle)
{
    RefPtr timeline = handle->bindingsTimeline();
    return timeline.leakRef();
}

void margen_animtimeline_set_timeline(WebAnimation* handle, AnimationTimeline* timeline)
{
    handle->setBindingsTimeline(timeline);
}

// animation.rangeStart (`is_end` 0) and animation.rangeEnd (1), as CSS text: "normal", "25%", "entry 10px". The setter returns 0 or
// the exception code + 1, a TypeError for text that is not a range.
void margen_animtimeline_range(WebAnimation* handle, int isEnd, char** text, size_t* length)
{
    auto& range = handle->range();
    *text = copyOut(isEnd ? timelineRangeText(range.end, range.endZoom) : timelineRangeText(range.start, range.startZoom), length);
}

int margen_animtimeline_set_range(WebAnimation* handle, int isEnd, const char* text, size_t length)
{
    return exceptionCode(setRange(*handle, isEnd, text, length));
}

// animation.currentTime (`is_start` 0) and animation.startTime (1), in the unit of the animation's timeline. The setter returns 0 or
// the exception code + 1, a TypeError for a time of the other unit.
void margen_animtimeline_time_of(WebAnimation* handle, int isStart, margen_animtimeline_time* out)
{
    *out = timeForHost(isStart ? handle->bindingsStartTime() : handle->bindingsCurrentTime());
}

int margen_animtimeline_set_time_of(WebAnimation* handle, int isStart, margen_animtimeline_time time)
{
    return exceptionCode(isStart ? handle->setBindingsStartTime(timeFromHost(time)) : handle->setBindingsCurrentTime(timeFromHost(time)));
}

// animation.overallProgress: 1 and the value, or 0 for null.
int margen_animtimeline_overall_progress(WebAnimation* handle, double* progress)
{
    auto value = handle->overallProgress();
    *progress = value.value_or(0);
    return !!value;
}

// ---- Geometry the host gives ----

// Geometry is kept in floats. Infinite, NaN and larger numbers have no place in it.
static bool isGeometry(std::initializer_list<double> numbers)
{
    return std::ranges::all_of(numbers, [](double number) {
        return std::abs(number) <= std::numeric_limits<float>::max();
    });
}

// The element is a scroll container with this geometry; null takes it back. A document stands for its scrolling element.
void margen_animtimeline_set_scroll_container(Node* node, const margen_animtimeline_scroll_container* container)
{
    if (container && !isGeometry({ container->scroll_left, container->scroll_top, container->client_width, container->client_height, container->scroll_width, container->scroll_height }))
        return;
    RefPtr element = dynamicDowncast<Element>(node);
    if (RefPtr document = documentOf(node)) {
        // Whether the body scrolls in quirks mode depends on its style.
        DocumentAnimationExtension::updateStyle(*document);
        element = document->scrollingElement();
    }
    if (!element)
        return;
    std::optional<HostScrollContainer> geometry;
    if (container) {
        geometry = HostScrollContainer {
            { static_cast<float>(container->scroll_left), static_cast<float>(container->scroll_top) },
            { static_cast<float>(container->client_width), static_cast<float>(container->client_height) },
            { static_cast<float>(container->scroll_width), static_cast<float>(container->scroll_height) },
        };
    }
    setHostScrollContainer(*element, WTF::move(geometry));
}

// The border box of the element, in the padding box of its scroll container as if nothing were scrolled; null takes it back.
void margen_animtimeline_set_box(Node* node, const margen_animtimeline_box* box)
{
    RefPtr element = dynamicDowncast<Element>(node);
    if (!element || (box && !isGeometry({ box->x, box->y, box->width, box->height })))
        return;
    std::optional<FloatRect> rect;
    if (box)
        rect = FloatRect(box->x, box->y, box->width, box->height);
    setHostBox(*element, WTF::move(rect));
}

// The strings and arrays returned here are allocated here, so they are freed here.
void margen_animtimeline_string_free(char* string)
{
    std::free(string);
}

void margen_animtimeline_list_free(WebAnimation** list)
{
    std::free(list);
}

void margen_animtimeline_events_free(margen_animtimeline_event* events)
{
    std::free(events);
}

void margen_animtimeline_keyframes_free(margen_animtimeline_computed_keyframe* keyframes, size_t count)
{
    for (size_t i = 0; i < count; ++i)
        std::free(keyframes[i].properties);
    std::free(keyframes);
}

} // extern "C"

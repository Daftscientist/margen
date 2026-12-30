/*
 * Runs the shared animation cases (bindings/conformance/animations.json) through the C++ layer (margen/margen.hpp),
 * against libmargen: CSS animations, transitions and element.animate() on the clock of a window that runs the Animations
 * engine.
 *
 *     animations ANIMATIONS.json
 *
 * The test double has no animations, so this runs against the engine only (bindings/conformance/run-engine.sh).
 *
 * SPDX-License-Identifier: LGPL-2.1-or-later
 */
#include <margen/margen.hpp>

#include "../../c/test/json.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <iterator>
#include <mutex>
#include <optional>
#include <stdexcept>
#include <string>
#include <vector>

using namespace margen;

namespace {

const char* const eventTypes[] = { "animationstart", "animationiteration", "animationend", "animationcancel", "transitionrun", "transitionstart", "transitionend",
    "transitioncancel" };
const char* const playStates[] = { "idle", "running", "paused", "finished" };
const char* const fillModes[] = { "none", "forwards", "backwards", "both", "auto" };
const char* const directions[] = { "normal", "reverse", "alternate", "alternate-reverse" };

std::string text(const json* object, const char* key)
{
    const char* value = json_get_string(object, key);
    if (!value)
        throw std::runtime_error(std::string("the case has no ") + key);
    return value;
}

template<typename Enum, size_t N> Enum named(const char* const (&names)[N], const std::string& name)
{
    auto found = std::find(std::begin(names), std::end(names), name);
    if (found == std::end(names))
        throw std::runtime_error("unknown name " + name);
    return static_cast<Enum>(found - std::begin(names));
}

void expect(const std::string& what, const std::string& got, const std::string& want)
{
    if (got != want)
        throw std::runtime_error(what + " is " + got + ", not " + want);
}

void expect(const std::string& what, std::optional<double> got, const json* want)
{
    std::optional<double> wanted = want->kind == JSON_NUMBER ? std::optional(want->number) : std::nullopt;
    auto shown = [](std::optional<double> value) { return value ? std::to_string(*value) : "null"; };
    if (got.has_value() != wanted.has_value() || (got && std::abs(*got - *wanted) > 1e-9))
        throw std::runtime_error(what + " is " + shown(got) + ", not " + shown(wanted));
}

/* A time: a number of milliseconds, the text of a percentage, or none. */
void expect(const std::string& what, const std::optional<F64orString>& got, const json* want)
{
    if (const auto* text = got ? std::get_if<std::string>(&*got) : nullptr)
        return expect(what, *text, want->kind == JSON_STRING ? want->string : "a number or none");
    expect(what, got ? std::optional(std::get<double>(*got)) : std::nullopt, want);
}

/* element.animate() with what a step describes. */
Animation animate(const Element& element, const json* step)
{
    std::vector<Keyframe> keyframes;
    const json* list = json_get(step, "keyframes");
    for (size_t i = 0; list && i < list->length; ++i) {
        const json* item = &list->items[i];
        Keyframe keyframe;
        if (const json* offset = json_get(item, "offset"))
            keyframe.offset = offset->number;
        if (const char* easing = json_get_string(item, "easing"))
            keyframe.easing = easing;
        const json* properties = json_get(item, "properties");
        keyframe.properties.emplace();
        for (size_t p = 0; p < properties->length; ++p)
            keyframe.properties->push_back({ .name = properties->keys[p], .value = properties->items[p].string });
        keyframes.push_back(std::move(keyframe));
    }
    if (const json* duration = json_get(step, "duration"))
        return element.animate(keyframes, F64orKeyframeAnimationOptions(duration->number));
    const json* given = json_get(step, "options");
    if (!given)
        return element.animate(keyframes);
    KeyframeAnimationOptions options;
    options.id = text(given, "id");
    options.duration = json_get(given, "duration")->number;
    options.delay = json_get(given, "delay")->number;
    options.iterations = json_get(given, "iterations")->number;
    options.fill = named<FillMode>(fillModes, text(given, "fill"));
    options.direction = named<PlaybackDirection>(directions, text(given, "direction"));
    options.easing = text(given, "easing");
    return element.animate(keyframes, options);
}

/* One case: its window, and the animation of its last "animate" or "animationOf" step. */
class Case {
public:
    explicit Case(const json* c)
        : m_window(init(c))
        , m_document(m_window.document())
        , m_listener(EventListener::create([this](const Event& event) { heard(event); }))
    {
        for (const char* type : eventTypes)
            m_document.add_event_listener(type, &m_listener);
        const json* steps = json_get(c, "steps");
        for (size_t i = 0; i < steps->length; ++i)
            step(steps->items[i].keys[0], &steps->items[i].items[0]);
        for (const char* type : eventTypes)
            m_document.remove_event_listener(type, &m_listener);
    }

private:
    static WindowInit init(const json* c)
    {
        WindowInit init;
        init.html = json_get_string(c, "html");
        init.engines = { Engine::Style, Engine::Animations };
        if (const json* names = json_get(c, "engines")) {
            init.engines.clear();
            for (size_t i = 0; i < names->length; ++i) {
                std::string name = names->items[i].string;
                init.engines.push_back(name == "Style" ? Engine::Style : name == "Layout" ? Engine::Layout : Engine::Animations);
            }
        }
        return init;
    }

    void heard(const Event& event)
    {
        auto target = event.get_target();
        auto element = target ? Element::downcast(*target) : std::nullopt;
        std::lock_guard lock(m_mutex);
        m_events.push_back(event.type() + " " + (element ? element->id() : "?"));
    }

    Element find(const std::string& selector) const
    {
        auto element = m_document.query_selector(selector);
        if (!element)
            throw std::runtime_error("no element matches " + selector);
        return *element;
    }

    void step(const std::string& name, const json* value)
    {
        if (name == "advance")
            m_window.advance(value->number);
        else if (name == "attribute")
            find(text(value, "selector")).set_attribute(text(value, "name"), text(value, "value"));
        else if (name == "scroll")
            find(text(value, "selector")).set_scroll_top(static_cast<int32_t>(json_get(value, "top")->number));
        else if (name == "style") {
            const char* pseudo = json_get_string(value, "pseudo");
            auto style = m_window.get_computed_style(find(text(value, "selector")), pseudo ? std::optional<std::string_view>(pseudo) : std::nullopt);
            expect(text(value, "property"), style.get_property_value(text(value, "property")), text(value, "is"));
        }
        else if (name == "width")
            expect(name, find(text(value, "selector")).get_bounding_client_rect().width(), json_get(value, "is"));
        else if (name == "animate")
            m_animation = animate(find(text(value, "selector")), value);
        else if (name == "animationOf")
            m_animation = find(value->string).get_animations().at(0);
        else if (name == "events") {
            std::vector<std::string> wanted;
            for (size_t i = 0; i < value->length; ++i)
                wanted.push_back(value->items[i].string);
            std::lock_guard lock(m_mutex);
            expect("the events", joined(m_events), joined(wanted));
            m_events.clear();
        } else if (name == "count")
            expect("the number of animations", double(m_document.get_animations().size()), value);
        else if (name == "fails")
            fails(value);
        else if (!m_animation)
            throw std::runtime_error("there is no animation for " + name);
        else if (name == "animation") {
            expect("playState", playStates[static_cast<int>(m_animation->get_play_state())], text(value, "playState"));
            expect("pending", m_animation->pending() ? "true" : "false", json_get(value, "pending")->boolean ? "true" : "false");
            expect("startTime", m_animation->start_time(), json_get(value, "startTime"));
            expect("currentTime", m_animation->current_time(), json_get(value, "currentTime"));
        } else if (name == "timing")
            timing(value);
        else if (name == "keyframes")
            keyframes(value);
        else if (name == "currentTime")
            m_animation->set_current_time(value->kind == JSON_STRING ? F64orString(value->string) : F64orString(value->number));
        else if (name == "updateTiming") {
            OptionalEffectTiming timing;
            if (const json* duration = json_get(value, "duration"))
                timing.duration = duration->number;
            if (const json* delay = json_get(value, "delay"))
                timing.delay = delay->number;
            m_animation->get_effect()->update_timing(timing);
        } else if (name == "call" && std::string(value->string) == "pause")
            m_animation->pause();
        else if (name == "call" && std::string(value->string) == "reverse")
            m_animation->reverse();
        else if (name == "call" && std::string(value->string) == "cancel")
            m_animation->cancel();
        else
            throw std::runtime_error("unknown step " + name);
    }

    static std::string joined(const std::vector<std::string>& lines)
    {
        std::string result = "[";
        for (auto& line : lines)
            result += (result.size() > 1 ? ", " : "") + line;
        return result + "]";
    }

    void timing(const json* want) const
    {
        ComputedEffectTiming got = m_animation->get_effect()->get_computed_timing();
        for (size_t i = 0; i < want->length; ++i) {
            std::string name = want->keys[i];
            const json* value = &want->items[i];
            if (name == "fill")
                expect(name, fillModes[static_cast<int>(got.fill)], value->string);
            else if (name == "direction")
                expect(name, directions[static_cast<int>(got.direction)], value->string);
            else if (name == "easing")
                expect(name, got.easing, value->string);
            else if (name == "duration")
                expect(name, got.duration, value);
            else if (name == "delay")
                expect(name, got.delay, value);
            else if (name == "iterations")
                expect(name, got.iterations, value);
            else if (name == "endTime")
                expect(name, got.end_time, value);
            else if (name == "activeDuration")
                expect(name, got.active_duration, value);
            else if (name == "localTime")
                expect(name, got.local_time, value);
            else if (name == "progress")
                expect(name, got.progress, value);
            else if (name == "currentIteration")
                expect(name, got.current_iteration, value);
            else
                throw std::runtime_error("unknown timing member " + name);
        }
    }

    /* Each keyframe as [offset, computedOffset, easing, number of properties]. */
    void keyframes(const json* want) const
    {
        auto got = KeyframeEffect::downcast(*m_animation->get_effect()).value().get_keyframes();
        if (got.size() != want->length)
            throw std::runtime_error("there are " + std::to_string(got.size()) + " keyframes, not " + std::to_string(want->length));
        for (size_t i = 0; i < got.size(); ++i) {
            const json* item = want->items[i].items;
            expect("offset", got[i].offset, &item[0]);
            expect("computedOffset", got[i].computed_offset, &item[1]);
            expect("easing", got[i].easing, item[2].string);
            expect("the number of properties", double(got[i].properties ? got[i].properties->size() : 0), &item[3]);
        }
    }

    void fails(const json* want) const
    {
        std::string what = text(want, "what");
        try {
            if (what == "advance")
                m_window.advance(0);
            else if (what == "animate")
                animate(find(text(want, "selector")), want);
            else
                find(text(want, "selector")).get_animations();
        } catch (const DomException& error) {
            expect("the name of the error", std::string(error.name()), text(want, "name"));
            const json* says = json_get(want, "says");
            for (size_t i = 0; i < says->length; ++i) {
                if (error.message().find(says->items[i].string) == std::string::npos)
                    throw std::runtime_error("the error does not say \"" + std::string(says->items[i].string) + "\": " + error.message());
            }
            return;
        }
        throw std::runtime_error(what + " worked instead of failing");
    }

    Window m_window;
    Document m_document;
    EventListener m_listener;
    std::optional<Animation> m_animation;
    std::mutex m_mutex;
    std::vector<std::string> m_events;
};

} // namespace

int main(int argc, char** argv)
{
    if (argc != 2) {
        std::fprintf(stderr, "usage: %s ANIMATIONS.json\n", argv[0]);
        return 2;
    }
    margen_testing_enable();
    json spec = json_read_file(argv[1]);
    const json* cases = json_get(&spec, "cases");
    size_t count = cases ? cases->length : 0;
    int failures = 0;
    for (size_t i = 0; i < count; ++i) {
        try {
            {
                Case run(&cases->items[i]);
            }
            if (margen_testing_live_objects())
                throw std::runtime_error(std::to_string(margen_testing_live_objects()) + " engine objects leaked");
        } catch (const std::exception& error) {
            std::fprintf(stderr, "c++ animations: %s: %s\n", text(&cases->items[i], "id").c_str(), error.what());
            ++failures;
        }
    }
    std::printf("c++ animations: %zu cases, %d failed\n", count, failures);
    json_free(&spec);
    return failures || !count ? 1 : 0;
}

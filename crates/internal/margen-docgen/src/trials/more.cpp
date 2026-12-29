// The examples that every language writes in its own way: settings, functions and values of more than one kind.

static margen::MutationObserver make_mutation_observer(margen::Window& window)
{
    auto list = window.document().query_selector("#list").value();
    auto observer = margen::MutationObserver::create(window.document(), [](auto, auto) { });
    observer.observe(list, margen::MutationObserverInit { .attributes = true, .attribute_old_value = true });
    list.set_attribute("class", "short");
    return observer;
}

static margen::MutationRecord make_mutation_record(margen::Window& window)
{
    return make_mutation_observer(window).take_records().at(0);
}

static margen::FormDataEvent make_form_data_event(margen::Window& window)
{
    return margen::FormDataEvent::create("formdata", { .form_data = make_form_data(window) });
}

static margen::RadioNodeList make_radio_node_list(margen::Window& window)
{
    return std::get<margen::RadioNodeList>(make_html_form_element(window).elements().named_item("size").value());
}

static void abort_signal_any(margen::Window& window)
{
    auto document = window.document();
    // [example AbortSignal.any]
    auto user = margen::AbortController::create(document);
    auto page = margen::AbortController::create(document);
    auto either = margen::AbortSignal::any(document, { user.signal(), page.signal() });
    bool stopped = either.aborted();
    show_flag("stopped", stopped);
    // [example end]
    show_finished();
}

static void abort_controller_constructor(margen::Window& window)
{
    auto document = window.document();
    // [example AbortController.constructor]
    auto controller = margen::AbortController::create(document);
    bool stopped = controller.signal().aborted();
    show_flag("stopped", stopped);
    // [example end]
    show_finished();
}

static void css_escape(margen::Window&)
{
    // [example CSS.escape]
    auto name = margen::CSS::escape("2 lemons");
    show_text("name", name);
    // [example end]
    show_finished();
}

static void css_supports(margen::Window& window)
{
    auto document = window.document();
    // [example CSS.supports]
    bool yes = margen::CSS::supports(document, "display", "grid");
    show_flag("yes", yes);
    // [example end]
    show_finished();
}

static void css_register_property(margen::Window& window)
{
    auto document = window.document();
    // [example CSS.registerProperty]
    margen::CSS::register_property(document, {
        .name = "--ripeness",
        .syntax = "<number>",
        .inherits = true,
        .initial_value = "1",
    });
    // [example end]
    show_finished();
}

static void element_attach_shadow(margen::Window& window)
{
    auto host = window.document().query_selector("#host").value();
    // [example Element.attachShadow]
    auto root = host.attach_shadow({ .mode = margen::ShadowRootMode::Open });
    root.set_text_content("Hello");
    auto text = root.text_content();
    show_maybe_text("text", text);
    // [example end]
    show_finished();
}

static void event_listener_constructor(margen::Window& window)
{
    auto button = make_event_target(window);
    // [example EventListener.constructor]
    auto listener = margen::EventListener::create([](const margen::Event& event) {
        std::cout << event.type() << '\n';
    });
    button.add_event_listener("click", &listener);
    button.dispatch_event(margen::Event::create("click"));
    // [example end]
    show_finished();
}

static void event_target_add_event_listener(margen::Window& window)
{
    auto button = make_event_target(window);
    // [example EventTarget.addEventListener]
    auto listener = margen::EventListener::create([](const margen::Event& event) {
        std::cout << event.type() << '\n';
    });
    button.add_event_listener("click", &listener);
    button.dispatch_event(margen::Event::create("click"));
    // [example end]
    show_finished();
}

static void event_target_remove_event_listener(margen::Window& window)
{
    auto button = make_event_target(window);
    // [example EventTarget.removeEventListener]
    auto listener = margen::EventListener::create([](const margen::Event&) {
        std::cout << "never printed\n";
    });
    button.add_event_listener("click", &listener);
    button.remove_event_listener("click", &listener);
    button.dispatch_event(margen::Event::create("click"));
    // [example end]
    show_finished();
}

static void form_data_event_constructor(margen::Window& window)
{
    auto data = make_form_data(window);
    // [example FormDataEvent.constructor]
    auto event = margen::FormDataEvent::create("formdata", { .form_data = data });
    bool known = event.form_data().has("email");
    show_flag("known", known);
    // [example end]
    show_finished();
}

static void html_element_hidden(margen::Window& window)
{
    auto element = make_html_element(window);
    // [example HTMLElement.hidden]
    element.set_hidden(true);
    bool hidden = element.has_attribute("hidden");
    show_flag("hidden", hidden);
    // [example end]
    show_finished();
}

static void html_form_controls_collection_named_item(margen::Window& window)
{
    auto controls = make_html_form_element(window).elements();
    // [example HTMLFormControlsCollection.namedItem]
    auto found = controls.named_item("size");
    if (!found)
        std::cout << "no such control\n";
    else if (auto* buttons = std::get_if<margen::RadioNodeList>(&*found))
        std::cout << buttons->value() << '\n';
    else
        std::cout << std::get<margen::Element>(*found).id() << '\n';
    // [example end]
    show_finished();
}

static void html_form_element_named_item(margen::Window& window)
{
    auto form = make_html_form_element(window);
    // [example HTMLFormElement.namedItem]
    auto found = form.named_item("email");
    if (!found)
        std::cout << "no such control\n";
    else if (auto* buttons = std::get_if<margen::RadioNodeList>(&*found))
        std::cout << buttons->value() << '\n';
    else
        std::cout << std::get<margen::Element>(*found).id() << '\n';
    // [example end]
    show_finished();
}

static void html_options_collection_add(margen::Window& window)
{
    auto document = window.document();
    auto options = make_html_select_element(window).options();
    // [example HTMLOptionsCollection.add]
    auto option = margen::HTMLOptionElement::downcast(document.create_element("option")).value();
    options.add(option);
    auto count = options.length();
    show_whole("count", count);
    // [example end]
    show_finished();
}

static void html_select_element_add(margen::Window& window)
{
    auto document = window.document();
    auto select = make_html_select_element(window);
    // [example HTMLSelectElement.add]
    auto option = margen::HTMLOptionElement::downcast(document.create_element("option")).value();
    select.add(option);
    auto count = select.length();
    show_whole("count", count);
    // [example end]
    show_finished();
}

static void mutation_observer_constructor(margen::Window& window)
{
    auto document = window.document();
    // [example MutationObserver.constructor]
    auto observer = margen::MutationObserver::create(document, [](auto records, auto) {
        std::cout << records.size() << " changes\n";
    });
    // [example end]
    show_nothing(observer);
    show_finished();
}

static void mutation_observer_observe(margen::Window& window)
{
    auto document = window.document();
    auto list = document.query_selector("#list").value();
    // [example MutationObserver.observe]
    auto observer = margen::MutationObserver::create(document, [](auto, auto) { });
    observer.observe(list, margen::MutationObserverInit { .child_list = true });
    list.append_child(document.create_element("li"));
    auto changes = observer.take_records();
    show_count("changes", changes.size());
    // [example end]
    show_finished();
}

static void mouse_event_constructor(margen::Window&)
{
    // [example MouseEvent.constructor]
    auto event = margen::MouseEvent::create("click", margen::MouseEventInit {
        .bubbles = true,
        .detail = 2,
        .ctrl_key = true,
        .client_x = 40,
        .client_y = 12,
    });
    auto held = event.ctrl_key();
    show_flag("held", held);
    // [example end]
    show_finished();
}

static void wheel_event_constructor(margen::Window&)
{
    // [example WheelEvent.constructor]
    auto event = margen::WheelEvent::create("wheel", margen::WheelEventInit { .bubbles = true, .delta_y = 120 });
    auto down = event.delta_y();
    show_number("down", down);
    // [example end]
    show_finished();
}

static void keyboard_event_constructor(margen::Window&)
{
    // [example KeyboardEvent.constructor]
    auto event = margen::KeyboardEvent::create("keydown", margen::KeyboardEventInit {
        .bubbles = true,
        .shift_key = true,
        .key = "A",
        .code = "KeyA",
    });
    auto key = event.key();
    show_text("key", key);
    // [example end]
    show_finished();
}

static void command_event_constructor(margen::Window&)
{
    // [example CommandEvent.constructor]
    auto event = margen::CommandEvent::create("command", margen::CommandEventInit { .command = "--sort" });
    auto command = event.command();
    show_text("command", command);
    // [example end]
    show_finished();
}

static void html_document_named_item(margen::Window& window)
{
    auto document = margen::HTMLDocument::downcast(window.document()).value();
    // [example HTMLDocument.namedItem]
    auto found = document.named_item("order");
    if (!found)
        std::cout << "nothing has this name\n";
    else if (auto* many = std::get_if<margen::HTMLCollection>(&*found))
        std::cout << many->length() << " of them\n";
    else
        std::cout << std::get<margen::Element>(*found).tag_name() << '\n';
    // [example end]
    show_finished();
}

static void media_query_list_add_listener(margen::Window& window)
{
    // [example MediaQueryList.addListener]
    auto listener = margen::EventListener::create([](const margen::Event& event) {
        std::cout << event.type() << '\n';
    });
    auto narrow = window.match_media("(max-width: 600px)");
    narrow.add_listener(&listener);
    window.resize_to(400, 700);
    // [example end]
    show_finished();
}

static void media_query_list_remove_listener(margen::Window& window)
{
    // [example MediaQueryList.removeListener]
    auto listener = margen::EventListener::create([](const margen::Event&) {
        std::cout << "never printed\n";
    });
    auto narrow = window.match_media("(max-width: 600px)");
    narrow.add_listener(&listener);
    narrow.remove_listener(&listener);
    window.resize_to(400, 700);
    // [example end]
    show_finished();
}

static void static_range_constructor(margen::Window& window)
{
    auto list = window.document().query_selector("#list").value();
    // [example StaticRange.constructor]
    auto range = margen::StaticRange::create({
        .start_container = list,
        .start_offset = 0,
        .end_container = list,
        .end_offset = 2,
    });
    auto end = range.end_offset();
    show_whole("end", end);
    // [example end]
    show_finished();
}

static void window_constructor(margen::Window&)
{
    // [example Window.constructor]
    margen::Window window({ .html = "<p>Hello</p>", .width = 800 });
    auto width = window.inner_width();
    show_whole("width", width);
    // [example end]
    show_finished();
}

static void window_has_engine(margen::Window& window)
{
    // [example Window.hasEngine]
    bool styled = window.has_engine(margen::Engine::Style);
    show_flag("styled", styled);
    // [example end]
    show_finished();
}

static void window_batch(margen::Window& window)
{
    // [example Window.batch]
    auto count = window.batch([&] {
        auto document = window.document();
        auto list = document.query_selector("#list").value();
        for (int n = 0; n < 100; ++n)
            list.append_child(document.create_element("li"));
        return list.child_element_count();
    });
    show_whole("count", count);
    // [example end]
    show_finished();
}

static void dom_matrix_constructor(margen::Window& window)
{
    auto document = window.document();
    // [example DOMMatrix.constructor]
    auto matrix = margen::DOMMatrix::create(document, "rotate(90deg)");
    double b = matrix.b();
    show_number("b", b);
    // [example end]
    show_finished();
}

static void dom_matrix_from_matrix(margen::Window&)
{
    // [example DOMMatrix.fromMatrix]
    auto matrix = margen::DOMMatrix::from_matrix(margen::DOMMatrixInit { .e = 10, .f = 20 });
    double e = matrix.e();
    show_number("e", e);
    // [example end]
    show_finished();
}

static void dom_matrix_read_only_constructor(margen::Window& window)
{
    auto document = window.document();
    // [example DOMMatrixReadOnly.constructor]
    auto matrix = margen::DOMMatrixReadOnly::create(document, "rotate(90deg)");
    double b = matrix.b();
    show_number("b", b);
    // [example end]
    show_finished();
}

static void dom_matrix_read_only_from_matrix(margen::Window&)
{
    // [example DOMMatrixReadOnly.fromMatrix]
    auto matrix = margen::DOMMatrixReadOnly::from_matrix(margen::DOMMatrixInit { .e = 10, .f = 20 });
    double e = matrix.e();
    show_number("e", e);
    // [example end]
    show_finished();
}

static void dom_matrix_multiply_self(margen::Window& window)
{
    auto matrix = make_dom_matrix(window);
    // [example DOMMatrix.multiplySelf]
    matrix.multiply_self(margen::DOMMatrixInit { .a = 2, .d = 2 });
    double e = matrix.e();
    show_number("e", e);
    // [example end]
    show_finished();
}

static void dom_matrix_pre_multiply_self(margen::Window& window)
{
    auto matrix = make_dom_matrix(window);
    // [example DOMMatrix.preMultiplySelf]
    matrix.pre_multiply_self(margen::DOMMatrixInit { .a = 2, .d = 2 });
    double e = matrix.e();
    show_number("e", e);
    // [example end]
    show_finished();
}

static void dom_matrix_read_only_multiply(margen::Window& window)
{
    auto matrix = make_dom_matrix_read_only(window);
    // [example DOMMatrixReadOnly.multiply]
    auto bigger = matrix.multiply(margen::DOMMatrixInit { .a = 2, .d = 2 });
    double a = bigger.a();
    show_number("a", a);
    // [example end]
    show_finished();
}

static void dom_matrix_read_only_transform_point(margen::Window& window)
{
    auto matrix = make_dom_matrix_read_only(window);
    // [example DOMMatrixReadOnly.transformPoint]
    auto moved = matrix.transform_point(margen::DOMPointInit { .x = 1, .y = 1 });
    double x = moved.x();
    show_number("x", x);
    // [example end]
    show_finished();
}

static void dom_point_from_point(margen::Window&)
{
    // [example DOMPoint.fromPoint]
    auto point = margen::DOMPoint::from_point(margen::DOMPointInit { .x = 10, .y = 20 });
    double x = point.x();
    show_number("x", x);
    // [example end]
    show_finished();
}

static void dom_point_read_only_from_point(margen::Window&)
{
    // [example DOMPointReadOnly.fromPoint]
    auto point = margen::DOMPointReadOnly::from_point(margen::DOMPointInit { .x = 10, .y = 20 });
    double x = point.x();
    show_number("x", x);
    // [example end]
    show_finished();
}

static void dom_point_read_only_matrix_transform(margen::Window& window)
{
    auto point = make_dom_point_read_only(window);
    // [example DOMPointReadOnly.matrixTransform]
    auto moved = point.matrix_transform(margen::DOMMatrixInit { .e = 5 });
    double x = moved.x();
    show_number("x", x);
    // [example end]
    show_finished();
}

static void dom_quad_constructor(margen::Window&)
{
    // [example DOMQuad.constructor]
    using Corner = margen::DOMPointInit;
    auto quad = margen::DOMQuad::create(Corner { 50, 0 }, Corner { 100, 50 }, Corner { 50, 100 }, Corner { 0, 50 });
    double width = quad.get_bounds().width();
    show_number("width", width);
    // [example end]
    show_finished();
}

static void dom_quad_from_rect(margen::Window&)
{
    // [example DOMQuad.fromRect]
    auto quad = margen::DOMQuad::from_rect(margen::DOMRectInit { .width = 100, .height = 50 });
    double width = quad.get_bounds().width();
    show_number("width", width);
    // [example end]
    show_finished();
}

static void dom_quad_from_quad(margen::Window&)
{
    // [example DOMQuad.fromQuad]
    auto right = std::make_shared<margen::DOMPointInit>(margen::DOMPointInit { .x = 100 });
    auto quad = margen::DOMQuad::from_quad(margen::DOMQuadInit { .p2 = right });
    double width = quad.get_bounds().width();
    show_number("width", width);
    // [example end]
    show_finished();
}

static void dom_rect_from_rect(margen::Window&)
{
    // [example DOMRect.fromRect]
    auto rect = margen::DOMRect::from_rect(margen::DOMRectInit { .x = 10, .width = 100, .height = 50 });
    double right = rect.right();
    show_number("right", right);
    // [example end]
    show_finished();
}

static void dom_rect_read_only_from_rect(margen::Window&)
{
    // [example DOMRectReadOnly.fromRect]
    auto rect = margen::DOMRectReadOnly::from_rect(margen::DOMRectInit { .x = 10, .width = 100, .height = 50 });
    double right = rect.right();
    show_number("right", right);
    // [example end]
    show_finished();
}

static margen::CSSAnimation make_css_animation(margen::Window& window)
{
    auto card = window.document().query_selector(".card").value();
    return margen::CSSAnimation::downcast(card.get_animations().at(0)).value();
}

static margen::CSSTransition make_css_transition(margen::Window& window)
{
    auto price = window.document().query_selector(".price").value();
    window.advance(0);
    price.set_attribute("class", "price sold");
    window.advance(0);
    return margen::CSSTransition::downcast(price.get_animations().at(0)).value();
}

static void element_animate(margen::Window& window)
{
    auto box = window.document().query_selector("#box").value();
    // [example Element.animate]
    margen::Keyframe from { .properties = std::vector<margen::KeyframeProperty> { { .name = "width", .value = "100px" } } };
    margen::Keyframe to { .properties = std::vector<margen::KeyframeProperty> { { .name = "width", .value = "200px" } } };
    auto animation = box.animate(std::vector { from, to }, 1000.0);
    window.advance(500);
    auto width = window.get_computed_style(box).get_property_value("width");
    show_text("width", width);
    // [example end]
    show_finished();
}

static void keyframe_effect_constructor(margen::Window& window)
{
    auto document = window.document();
    auto box = document.query_selector("#box").value();
    // [example KeyframeEffect.constructor]
    margen::Keyframe from { .properties = std::vector<margen::KeyframeProperty> { { .name = "width", .value = "100px" } } };
    margen::Keyframe to { .properties = std::vector<margen::KeyframeProperty> { { .name = "width", .value = "200px" } } };
    margen::KeyframeEffectOptions options;
    options.duration = 1000.0;
    options.iterations = 2;
    auto effect = margen::KeyframeEffect::create(document, &box, std::vector { from, to }, options);
    auto animation = margen::Animation::create(document, &effect);
    animation.play();
    window.advance(1500);
    auto width = window.get_computed_style(box).get_property_value("width");
    show_text("width", width);
    // [example end]
    show_finished();
}

static void keyframe_effect_set_keyframes(margen::Window& window)
{
    auto box = window.document().query_selector("#box").value();
    auto effect = margen::KeyframeEffect::downcast(make_animation(window).get_effect().value()).value();
    // [example KeyframeEffect.setKeyframes]
    margen::Keyframe from { .properties = std::vector<margen::KeyframeProperty> { { .name = "width", .value = "0px" } } };
    margen::Keyframe to { .properties = std::vector<margen::KeyframeProperty> { { .name = "width", .value = "40px" } } };
    effect.set_keyframes(std::vector { from, to });
    auto width = window.get_computed_style(box).get_property_value("width");
    show_text("width", width);
    // [example end]
    show_finished();
}

static void animation_effect_get_timing(margen::Window& window)
{
    auto effect = make_animation(window).get_effect().value();
    // [example AnimationEffect.getTiming]
    auto timing = effect.get_timing();
    double iterations = timing.iterations;
    show_number("iterations", iterations);
    // [example end]
    show_finished();
}

static void animation_effect_get_computed_timing(margen::Window& window)
{
    auto effect = make_animation(window).get_effect().value();
    // [example AnimationEffect.getComputedTiming]
    auto timing = effect.get_computed_timing();
    auto progress = timing.progress;
    show_maybe_number("progress", progress);
    // [example end]
    show_finished();
}

static void animation_effect_update_timing(margen::Window& window)
{
    auto effect = make_animation(window).get_effect().value();
    // [example AnimationEffect.updateTiming]
    margen::OptionalEffectTiming timing;
    timing.duration = 500.0;
    effect.update_timing(timing);
    auto progress = effect.get_computed_timing().progress;
    show_maybe_number("progress", progress);
    // [example end]
    show_finished();
}

static const std::string html = "<link rel=stylesheet href='https://example.com/a.css'><h1>Hello</h1>";

static margen::load::Response answer(const margen::load::Request&)
{
    return margen::load::Response(200).header("Content-Type", "text/css").body("h1 { color: green }");
}

static margen::Window open_page()
{
    return margen::Window({ .html = html, .engines = { margen::Engine::Style, margen::Load(answer) } });
}

static margen::load::Recording make_recording()
{
    margen::load::Recording recording;
    margen::load::Controls controls { margen::load::Hook(answer) };
    controls.record(recording);
    margen::Window({ .html = html, .engines = { margen::Load(controls.hook()) } }).loaded();
    return recording;
}

static void window_loaded(margen::Window&)
{
    margen::Window window = open_page();
    // [example Window.loaded]
    window.loaded();
    bool complete = window.document().get_ready_state() == margen::DocumentReadyState::Complete;
    show_flag("complete", complete);
    // [example end]
    show_finished();
}

static void window_poll_loaded(margen::Window&)
{
    margen::Window window = open_page();
    // [example Window.pollLoaded]
    while (!window.poll_loaded())
        std::this_thread::yield(); // your event loop's turn
    bool complete = window.document().get_ready_state() == margen::DocumentReadyState::Complete;
    show_flag("complete", complete);
    // [example end]
    show_finished();
}

static void window_event_target(margen::Window&)
{
    margen::Window window = open_page();
    // [example Window.eventTarget]
    auto listener = margen::EventListener::create([](const margen::Event& event) {
        std::cout << event.type() << '\n';
    });
    window.event_target().add_event_listener("load", &listener);
    window.loaded();
    // [example end]
    show_finished();
}

static void load_constructor(margen::Window&)
{
    // [example Load.constructor]
    margen::Load load([](const margen::load::Request& request) {
        if (request.url() != "https://example.com/a.css")
            return margen::load::Response(404);
        return margen::load::Response(200).header("Content-Type", "text/css").body("h1 { color: green }");
    });
    margen::Window window({
        .html = "<link rel=stylesheet href='https://example.com/a.css'><h1>Hello</h1>",
        .engines = { margen::Engine::Style, load },
    });
    window.loaded();
    auto heading = window.document().query_selector("h1").value();
    auto color = window.get_computed_style(heading).get_property_value("color");
    show_text("color", color);
    // [example end]
    show_finished();
}

static void controls_constructor(margen::Window&)
{
    // [example Controls.constructor]
    margen::load::Controls controls { margen::load::Hook(answer) };
    controls.allow(margen::load::Rule().host("*.my-site.example"));
    controls.limit(MARGEN_LOAD_LIMIT_REQUESTS, 100);
    margen::Window window({ .html = html, .engines = { margen::Engine::Style, margen::Load(controls.hook()) } });
    window.loaded();
    bool loaded = controls.log().at(0).loaded;
    show_flag("loaded", loaded);
    // [example end]
    show_finished();
}

static void controls_log(margen::Window&)
{
    margen::load::Controls controls { margen::load::Hook(answer) };
    margen::Window window({ .html = html, .engines = { margen::Load(controls.hook()) } });
    // [example Controls.log]
    window.loaded();
    auto entry = controls.log().at(0);
    auto url = entry.url;
    auto status = entry.status;
    show_text("url", url);
    show_whole("status", status);
    // [example end]
    show_finished();
}

static void recording_constructor(margen::Window&)
{
    // [example Recording.constructor]
    margen::load::Recording recording;
    margen::load::Controls controls { margen::load::Hook(answer) };
    controls.record(recording);
    margen::Window window({ .html = html, .engines = { margen::Engine::Style, margen::Load(controls.hook()) } });
    window.loaded();
    size_t answers = recording.size();
    show_whole("answers", answers);
    // [example end]
    show_finished();
}

static void recording_save(margen::Window&)
{
    margen::load::Recording recording = make_recording();
    // [example Recording.save]
    std::vector<uint8_t> bytes = recording.save();
    std::ofstream file("page.recording", std::ios::binary);
    file.write(reinterpret_cast<const char*>(bytes.data()), std::streamsize(bytes.size()));
    // [example end]
    show_finished();
}

static void recording_load(margen::Window&)
{
    std::vector<uint8_t> bytes = make_recording().save();
    // [example Recording.load]
    auto recording = margen::load::Recording::load(bytes);
    size_t answers = recording.size();
    show_whole("answers", answers);
    // [example end]
    show_finished();
}

static void recording_replay(margen::Window&)
{
    margen::load::Recording recording = make_recording();
    // [example Recording.replay]
    margen::Window window({ .html = html, .engines = { margen::Engine::Style, margen::Load(recording.replay()) } });
    window.loaded();
    // [example end]
    show_text("color", window.get_computed_style(window.document().query_selector("h1").value()).get_property_value("color"));
    show_finished();
}

static void cache_constructor(margen::Window&)
{
    // [example Cache.constructor]
    margen::load::Cache cache(10'000'000);
    for (int n = 0; n < 2; ++n) {
        margen::load::Controls controls { margen::load::Hook(answer) };
        controls.cache(cache);
        margen::Window window({ .html = html, .engines = { margen::Engine::Style, margen::Load(controls.hook()) } });
        window.loaded();
    }
    size_t responses = cache.size();
    show_whole("responses", responses);
    // [example end]
    show_finished();
}

static void svg_path_element_set_path_data(margen::Window& window)
{
    auto path = make_svg_path_element(window);
    // [example SVGPathElement.setPathData]
    std::vector<margen::SVGPathSegment> line = { { "M", { { 0, 0 } } }, { "L", { { 10, 5 } } } };
    path.set_path_data(line);
    auto commands = path.get_path_data();
    show_count("commands", commands.size());
    // [example end]
    show_finished();
}

static void svg_path_element_get_path_segment_at_length(margen::Window& window)
{
    auto path = make_svg_path_element(window);
    // [example SVGPathElement.getPathSegmentAtLength]
    auto command = path.get_path_segment_at_length(25);
    auto letter = command.value().type;
    show_text("letter", letter);
    // [example end]
    show_finished();
}

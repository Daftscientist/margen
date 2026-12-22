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

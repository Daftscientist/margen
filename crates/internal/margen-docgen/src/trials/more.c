/* The examples that every language writes in its own way: settings, functions and values of more than one kind. */

static margen_element* find(margen_window* window, const char* selector)
{
    margen_element* found = NULL;
    check(margen_document_query_selector(margen_window_document(window), margen_str_from_cstr(selector), &found));
    return found;
}

static void ignore(void* user_data, margen_mutation_record_slice records, margen_mutation_observer* observer)
{
    (void)user_data;
    (void)records;
    (void)observer;
}

static margen_mutation_observer* make_mutation_observer(margen_window* window)
{
    margen_element* list = find(window, "#list");
    margen_mutation_observer* observer = NULL;
    check(margen_mutation_observer_new(margen_window_document(window), (margen_mutation_callback) { ignore, NULL, NULL }, &observer));
    margen_mutation_observer_init init;
    margen_mutation_observer_init_default(&init);
    init.has_attributes = init.attributes = true;
    init.has_attribute_old_value = init.attribute_old_value = true;
    check(margen_mutation_observer_observe(observer, margen_element_as_node(list), &init));
    check(margen_element_set_attribute(list, margen_str_from_cstr("class"), margen_str_from_cstr("short")));
    return observer;
}

static margen_mutation_record* make_mutation_record(margen_window* window)
{
    margen_mutation_record_array records;
    check(margen_mutation_observer_take_records(make_mutation_observer(window), &records));
    return records.items[0];
}

static margen_form_data_event* make_form_data_event(margen_window* window)
{
    margen_form_data_event_init init;
    margen_form_data_event_init_default(&init);
    init.form_data = make_form_data(window);
    margen_form_data_event* event = NULL;
    check(margen_form_data_event_new(margen_str_from_cstr("formdata"), &init, &event));
    return event;
}

static margen_radio_node_list* make_radio_node_list(margen_window* window)
{
    margen_radio_node_list_or_element_result found;
    check(margen_html_form_element_named_item(make_html_form_element(window), margen_str_from_cstr("size"), &found));
    return found.value.radio_node_list;
}

/* [example AbortSignal.any] */
static margen_status is_either_stopped(margen_document* document, margen_abort_signal* user, margen_abort_signal* page, bool* stopped)
{
    margen_abort_signal* signals[] = { user, page };
    margen_abort_signal* either = NULL;
    margen_status status = margen_abort_signal_any(document, (margen_abort_signal_slice) { signals, 2 }, &either);
    if (status == MARGEN_OK) {
        *stopped = margen_abort_signal_aborted(either);
        margen_abort_signal_release(either);
    }
    return status;
}
/* [example end] */

static margen_status abort_signal_any(margen_window* window)
{
    bool stopped = true;
    margen_status status = is_either_stopped(margen_window_document(window), make_abort_signal(window), make_abort_signal(window), &stopped);
    show_flag("stopped", stopped);
    show_finished();
    return status;
}

static margen_status abort_controller_constructor(margen_window* window)
{
    margen_document* document = margen_window_document(window);
    margen_status status;
    /* [example AbortController.constructor] */
    margen_abort_controller* controller = NULL;
    status = margen_abort_controller_new(document, &controller);
    /* ... give margen_abort_controller_signal(controller) to a listener ... */
    margen_abort_controller_release(controller);
    /* [example end] */
    show_finished();
    return status;
}

static margen_status css_escape(margen_window* window)
{
    (void)window;
    margen_status status;
    /* [example CSS.escape] */
    margen_string name = { NULL, 0 };
    status = margen_css_escape(margen_str_from_cstr("2 lemons"), &name);
    show_text("name", name);
    margen_string_free(name);
    /* [example end] */
    show_finished();
    return status;
}

static margen_status css_supports(margen_window* window)
{
    margen_document* document = margen_window_document(window);
    margen_status status;
    /* [example CSS.supports] */
    bool yes = false;
    status = margen_css_supports(document, margen_str_from_cstr("display"), margen_str_from_cstr("grid"), &yes);
    show_flag("yes", yes);
    /* [example end] */
    show_finished();
    return status;
}

static margen_status css_register_property(margen_window* window)
{
    margen_document* document = margen_window_document(window);
    margen_status status;
    /* [example CSS.registerProperty] */
    margen_domcss_custom_property_descriptor property;
    margen_domcss_custom_property_descriptor_default(&property);
    property.name = margen_str_from_cstr("--ripeness");
    property.syntax = margen_str_from_cstr("<number>");
    property.inherits = true;
    property.initial_value = margen_str_from_cstr("1");
    status = margen_css_register_property(document, &property);
    /* [example end] */
    show_finished();
    return status;
}

static margen_status element_attach_shadow(margen_window* window)
{
    margen_element* host = find(window, "#host");
    margen_status status;
    /* [example Element.attachShadow] */
    margen_shadow_root_init init;
    margen_shadow_root_init_default(&init);
    init.mode = MARGEN_SHADOW_ROOT_MODE_OPEN;

    margen_shadow_root* root = NULL;
    status = margen_element_attach_shadow(host, &init, &root);
    /* ... add nodes to margen_shadow_root_as_node(root) ... */
    margen_shadow_root_release(root);
    /* [example end] */
    show_finished();
    return status;
}

/* [example EventListener.constructor] */
static void on_click(void* user_data, margen_event* event)
{
    int* clicks = user_data;
    (void)event;
    *clicks += 1;
}

static margen_event_listener* count_clicks(int* clicks)
{
    /* No function frees the counter: it belongs to the caller. */
    return margen_event_listener_new(on_click, clicks, NULL);
}
/* [example end] */

static margen_status event_listener_constructor(margen_window* window)
{
    (void)window;
    int clicks = 0;
    margen_event_listener_release(count_clicks(&clicks));
    show_finished();
    return MARGEN_OK;
}

/* [example EventTarget.addEventListener] */
static margen_status listen(margen_event_target* button, int* clicks)
{
    margen_event_listener* listener = margen_event_listener_new(on_click, clicks, NULL);
    margen_status status = margen_event_target_add_event_listener(button, margen_str_from_cstr("click"), listener, NULL);
    margen_event_listener_release(listener); /* the button keeps it now */
    return status;
}
/* [example end] */

static margen_status click(margen_event_target* target)
{
    margen_event* event = NULL;
    bool result = false;
    check(margen_event_new(margen_str_from_cstr("click"), NULL, &event));
    return margen_event_target_dispatch_event(target, event, &result);
}

static margen_status event_target_add_event_listener(margen_window* window)
{
    int clicks = 0;
    margen_event_target* button = make_event_target(window);
    check(listen(button, &clicks));
    check(click(button));
    show_whole("clicks", clicks);
    show_finished();
    return MARGEN_OK;
}

/* [example EventTarget.removeEventListener] */
static margen_status stop_listening(margen_event_target* button, margen_event_listener* listener)
{
    /* The same listener object that was added. */
    return margen_event_target_remove_event_listener(button, margen_str_from_cstr("click"), listener, NULL);
}
/* [example end] */

static margen_status event_target_remove_event_listener(margen_window* window)
{
    int clicks = 0;
    margen_event_target* button = make_event_target(window);
    margen_event_listener* listener = count_clicks(&clicks);
    check(margen_event_target_add_event_listener(button, margen_str_from_cstr("click"), listener, NULL));
    check(stop_listening(button, listener));
    check(click(button));
    show_whole("clicks", clicks);
    show_finished();
    return MARGEN_OK;
}

static margen_status form_data_event_constructor(margen_window* window)
{
    margen_form_data* data = make_form_data(window);
    margen_status status;
    /* [example FormDataEvent.constructor] */
    margen_form_data_event_init init;
    margen_form_data_event_init_default(&init);
    init.form_data = data;

    margen_form_data_event* event = NULL;
    status = margen_form_data_event_new(margen_str_from_cstr("formdata"), &init, &event);
    margen_form_data_event_release(event);
    /* [example end] */
    show_finished();
    return status;
}

static margen_status html_element_hidden(margen_window* window)
{
    margen_html_element* element = make_html_element(window);
    margen_status status;
    /* [example HTMLElement.hidden] */
    margen_bool_or_f64_or_string hidden = { .tag = MARGEN_BOOL_OR_F64_OR_STRING_BOOL, .value.bool_value = true };
    status = margen_html_element_set_hidden(element, &hidden);
    /* [example end] */
    show_finished();
    return status;
}

/* [example HTMLFormControlsCollection.namedItem] */
static margen_status print_choice(margen_html_form_controls_collection* controls)
{
    margen_radio_node_list_or_element_result found;
    margen_status status = margen_html_form_controls_collection_named_item(controls, margen_str_from_cstr("size"), &found);
    if (status != MARGEN_OK)
        return status;
    if (found.tag == MARGEN_RADIO_NODE_LIST_OR_ELEMENT_RADIO_NODE_LIST) {
        margen_string value = margen_radio_node_list_value(found.value.radio_node_list);
        printf("%s\n", value.data);
        margen_string_free(value);
    }
    margen_radio_node_list_or_element_result_clear(&found);
    return status;
}
/* [example end] */

static margen_status html_form_controls_collection_named_item(margen_window* window)
{
    margen_status status = print_choice(margen_html_form_element_elements(make_html_form_element(window)));
    show_finished();
    return status;
}

/* [example HTMLFormElement.namedItem] */
static margen_status print_control(margen_html_form_element* form)
{
    margen_radio_node_list_or_element_result found;
    margen_status status = margen_html_form_element_named_item(form, margen_str_from_cstr("email"), &found);
    if (status != MARGEN_OK)
        return status;
    if (found.tag == MARGEN_RADIO_NODE_LIST_OR_ELEMENT_ELEMENT) {
        margen_string id = margen_element_id(found.value.element);
        printf("%s\n", id.data);
        margen_string_free(id);
    }
    margen_radio_node_list_or_element_result_clear(&found);
    return status;
}
/* [example end] */

static margen_status html_form_element_named_item(margen_window* window)
{
    margen_status status = print_control(make_html_form_element(window));
    show_finished();
    return status;
}

static margen_html_option_element* new_option(margen_window* window)
{
    margen_element* option = NULL;
    check(margen_document_create_element(margen_window_document(window), margen_str_from_cstr("option"), NULL, &option));
    return margen_html_option_element_downcast(margen_element_as_event_target(option));
}

static margen_status html_options_collection_add(margen_window* window)
{
    margen_html_options_collection* options = margen_html_select_element_options(make_html_select_element(window));
    margen_html_option_element* option = new_option(window);
    margen_status status;
    /* [example HTMLOptionsCollection.add] */
    margen_html_option_element_or_html_opt_group_element item = {
        .tag = MARGEN_HTML_OPTION_ELEMENT_OR_HTML_OPT_GROUP_ELEMENT_HTML_OPTION_ELEMENT,
        .value.html_option_element = option,
    };
    status = margen_html_options_collection_add(options, item, NULL); /* NULL: at the end */
    /* [example end] */
    show_whole("length", margen_html_options_collection_length(options));
    show_finished();
    return status;
}

static margen_status html_select_element_add(margen_window* window)
{
    margen_html_select_element* select = make_html_select_element(window);
    margen_html_option_element* option = new_option(window);
    margen_status status;
    /* [example HTMLSelectElement.add] */
    margen_html_option_element_or_html_opt_group_element item = {
        .tag = MARGEN_HTML_OPTION_ELEMENT_OR_HTML_OPT_GROUP_ELEMENT_HTML_OPTION_ELEMENT,
        .value.html_option_element = option,
    };
    status = margen_html_select_element_add(select, item, NULL); /* NULL: at the end */
    /* [example end] */
    show_whole("length", margen_html_select_element_length(select));
    show_finished();
    return status;
}

/* [example MutationObserver.constructor] */
static void on_change(void* user_data, margen_mutation_record_slice records, margen_mutation_observer* observer)
{
    (void)user_data;
    (void)observer;
    printf("%zu changes\n", records.len);
}

static margen_status watch(margen_document* document, margen_mutation_observer** observer)
{
    margen_mutation_callback callback = { .invoke = on_change };
    return margen_mutation_observer_new(document, callback, observer);
}
/* [example end] */

static margen_status mutation_observer_constructor(margen_window* window)
{
    margen_mutation_observer* observer = NULL;
    margen_status status = watch(margen_window_document(window), &observer);
    show_finished();
    return status;
}

static margen_status mutation_observer_observe(margen_window* window)
{
    margen_node* list = margen_element_as_node(find(window, "#list"));
    margen_mutation_observer* observer = NULL;
    check(watch(margen_window_document(window), &observer));
    margen_status status;
    /* [example MutationObserver.observe] */
    margen_mutation_observer_init what;
    margen_mutation_observer_init_default(&what);
    what.child_list = true;
    status = margen_mutation_observer_observe(observer, list, &what);
    /* [example end] */
    show_finished();
    return status;
}

static margen_status static_range_constructor(margen_window* window)
{
    margen_node* list = margen_element_as_node(find(window, "#list"));
    margen_status status;
    /* [example StaticRange.constructor] */
    margen_static_range_init init;
    margen_static_range_init_default(&init);
    init.start_container = list;
    init.end_container = list;
    init.end_offset = 2;

    margen_static_range* range = NULL;
    status = margen_static_range_new(&init, &range);
    margen_static_range_release(range);
    /* [example end] */
    show_finished();
    return status;
}

/* [example Window.constructor] */
static margen_status open_page(margen_window** window)
{
    margen_window_init init;
    margen_window_init_default(&init);
    init.html = margen_str_from_cstr("<p>Hello</p>");
    init.width = 800;
    return margen_window_new(&init, window);
}
/* [example end] */

static margen_status window_constructor(margen_window* window)
{
    margen_window* other = NULL;
    (void)window;
    check(open_page(&other));
    show_whole("width", margen_window_inner_width(other));
    margen_window_release(other);
    show_finished();
    return MARGEN_OK;
}

static margen_status window_has_engine(margen_window* window)
{
    /* [example Window.hasEngine] */
    bool styled = margen_window_has_engine(window, MARGEN_ENGINE_STYLE);
    show_flag("styled", styled);
    /* [example end] */
    show_finished();
    return MARGEN_OK;
}

/* [example Window.batch] */
static void count_up(void* data)
{
    margen_element* list = data;
    for (int n = 0; n < 100; n++)
        margen_element_set_attribute(list, margen_str_from_cstr("class"), margen_str_from_cstr("long"));
}

static bool mark(margen_element* list)
{
    return margen_run_on_document_thread(count_up, list);
}
/* [example end] */

static margen_status window_batch(margen_window* window)
{
    margen_element* list = make_element_named_list(window);
    show_flag("ran", mark(list));
    margen_element_release(list);
    show_finished();
    return MARGEN_OK;
}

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

static margen_status mouse_event_constructor(margen_window* window)
{
    (void)window;
    margen_status status;
    /* [example MouseEvent.constructor] */
    margen_mouse_event_init init;
    margen_mouse_event_init_default(&init);
    init.bubbles = true;
    init.detail = 2;
    init.ctrl_key = true;
    init.client_x = 40;
    init.client_y = 12;

    margen_mouse_event* event = NULL;
    status = margen_mouse_event_new(margen_str_from_cstr("click"), &init, &event);
    /* [example end] */
    if (status != MARGEN_OK)
        return status;
    show_flag("held", margen_mouse_event_ctrl_key(event));
    margen_mouse_event_release(event);
    show_finished();
    return MARGEN_OK;
}

static margen_status wheel_event_constructor(margen_window* window)
{
    (void)window;
    margen_status status;
    /* [example WheelEvent.constructor] */
    margen_wheel_event_init init;
    margen_wheel_event_init_default(&init);
    init.bubbles = true;
    init.delta_y = 120;

    margen_wheel_event* event = NULL;
    status = margen_wheel_event_new(margen_str_from_cstr("wheel"), &init, &event);
    /* [example end] */
    if (status != MARGEN_OK)
        return status;
    show_number("down", margen_wheel_event_delta_y(event));
    margen_wheel_event_release(event);
    show_finished();
    return MARGEN_OK;
}

static margen_status keyboard_event_constructor(margen_window* window)
{
    (void)window;
    margen_status status;
    /* [example KeyboardEvent.constructor] */
    margen_keyboard_event_init init;
    margen_keyboard_event_init_default(&init);
    init.bubbles = true;
    init.shift_key = true;
    init.key = margen_str_from_cstr("A");
    init.code = margen_str_from_cstr("KeyA");

    margen_keyboard_event* event = NULL;
    status = margen_keyboard_event_new(margen_str_from_cstr("keydown"), &init, &event);
    /* [example end] */
    if (status != MARGEN_OK)
        return status;
    margen_string key = margen_keyboard_event_key(event);
    show_text("key", key);
    margen_string_free(key);
    margen_keyboard_event_release(event);
    show_finished();
    return MARGEN_OK;
}

static margen_status command_event_constructor(margen_window* window)
{
    (void)window;
    margen_status status;
    /* [example CommandEvent.constructor] */
    margen_command_event_init init;
    margen_command_event_init_default(&init);
    init.command = margen_str_from_cstr("--sort");

    margen_command_event* event = NULL;
    status = margen_command_event_new(margen_str_from_cstr("command"), &init, &event);
    /* [example end] */
    if (status != MARGEN_OK)
        return status;
    margen_string command = margen_command_event_command(event);
    show_text("command", command);
    margen_string_free(command);
    margen_command_event_release(event);
    show_finished();
    return MARGEN_OK;
}

/* [example HTMLDocument.namedItem] */
static margen_status print_named(margen_html_document* document)
{
    margen_element_or_html_collection_result found;
    margen_status status = margen_html_document_named_item(document, margen_str_from_cstr("order"), &found);
    if (status != MARGEN_OK)
        return status;
    if (found.tag == MARGEN_ELEMENT_OR_HTML_COLLECTION_ELEMENT) {
        margen_string tag = margen_element_tag_name(found.value.element);
        printf("%s\n", tag.data);
        margen_string_free(tag);
    }
    margen_element_or_html_collection_result_clear(&found);
    return status;
}
/* [example end] */

static margen_status html_document_named_item(margen_window* window)
{
    margen_event_target* document = margen_document_as_event_target(margen_window_document(window));
    margen_status status = print_named(margen_html_document_downcast(document));
    show_finished();
    return status;
}

/* [example MediaQueryList.addListener] */
static margen_status hear_changes(margen_media_query_list* narrow, int* changes)
{
    margen_event_listener* listener = margen_event_listener_new(on_click, changes, NULL);
    margen_status status = margen_media_query_list_add_listener(narrow, listener);
    margen_event_listener_release(listener); /* the list keeps it now */
    return status;
}
/* [example end] */

static margen_status media_query_list_add_listener(margen_window* window)
{
    int changes = 0;
    margen_media_query_list* narrow = NULL;
    check(margen_window_match_media(window, margen_str_from_cstr("(max-width: 600px)"), &narrow));
    check(hear_changes(narrow, &changes));
    check(margen_window_resize_to(window, 400, 700));
    show_whole("changes", changes);
    margen_media_query_list_release(narrow);
    show_finished();
    return MARGEN_OK;
}

/* [example MediaQueryList.removeListener] */
static margen_status hear_no_more(margen_media_query_list* narrow, margen_event_listener* listener)
{
    /* The same listener object that was added. */
    return margen_media_query_list_remove_listener(narrow, listener);
}
/* [example end] */

static margen_status media_query_list_remove_listener(margen_window* window)
{
    int changes = 0;
    margen_event_listener* listener = count_clicks(&changes);
    margen_media_query_list* narrow = NULL;
    check(margen_window_match_media(window, margen_str_from_cstr("(max-width: 600px)"), &narrow));
    check(margen_media_query_list_add_listener(narrow, listener));
    check(hear_no_more(narrow, listener));
    check(margen_window_resize_to(window, 400, 700));
    show_whole("changes", changes);
    margen_event_listener_release(listener);
    margen_media_query_list_release(narrow);
    show_finished();
    return MARGEN_OK;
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

static margen_status dom_matrix_constructor(margen_window* window)
{
    margen_document* document = margen_window_document(window);
    margen_status status;
    /* [example DOMMatrix.constructor] */
    margen_string_or_f64_sequence css = { .tag = MARGEN_STRING_OR_F64_SEQUENCE_STRING };
    css.value.string = margen_str_from_cstr("rotate(90deg)");
    margen_dom_matrix* matrix = NULL;
    status = margen_dom_matrix_new(document, &css, &matrix);
    double b = margen_dom_matrix_b(matrix);
    show_number("b", b);
    margen_dom_matrix_release(matrix);
    /* [example end] */
    show_finished();
    return status;
}

static margen_status dom_matrix_from_matrix(margen_window* window)
{
    (void)window;
    margen_status status;
    /* [example DOMMatrix.fromMatrix] */
    margen_dom_matrix_init numbers;
    margen_dom_matrix_init_default(&numbers);
    numbers.has_e = numbers.has_f = true;
    numbers.e = 10;
    numbers.f = 20;
    margen_dom_matrix* matrix = NULL;
    status = margen_dom_matrix_from_matrix(&numbers, &matrix);
    double e = margen_dom_matrix_e(matrix);
    show_number("e", e);
    margen_dom_matrix_release(matrix);
    /* [example end] */
    show_finished();
    return status;
}

static margen_status dom_matrix_read_only_constructor(margen_window* window)
{
    margen_document* document = margen_window_document(window);
    margen_status status;
    /* [example DOMMatrixReadOnly.constructor] */
    margen_string_or_f64_sequence css = { .tag = MARGEN_STRING_OR_F64_SEQUENCE_STRING };
    css.value.string = margen_str_from_cstr("rotate(90deg)");
    margen_dom_matrix_read_only* matrix = NULL;
    status = margen_dom_matrix_read_only_new(document, &css, &matrix);
    double b = margen_dom_matrix_read_only_b(matrix);
    show_number("b", b);
    margen_dom_matrix_read_only_release(matrix);
    /* [example end] */
    show_finished();
    return status;
}

static margen_status dom_matrix_read_only_from_matrix(margen_window* window)
{
    (void)window;
    margen_status status;
    /* [example DOMMatrixReadOnly.fromMatrix] */
    margen_dom_matrix_init numbers;
    margen_dom_matrix_init_default(&numbers);
    numbers.has_e = numbers.has_f = true;
    numbers.e = 10;
    numbers.f = 20;
    margen_dom_matrix_read_only* matrix = NULL;
    status = margen_dom_matrix_read_only_from_matrix(&numbers, &matrix);
    double e = margen_dom_matrix_read_only_e(matrix);
    show_number("e", e);
    margen_dom_matrix_read_only_release(matrix);
    /* [example end] */
    show_finished();
    return status;
}

static margen_status dom_matrix_multiply_self(margen_window* window)
{
    margen_dom_matrix* matrix = make_dom_matrix(window);
    margen_status status;
    /* [example DOMMatrix.multiplySelf] */
    margen_dom_matrix_init twice;
    margen_dom_matrix_init_default(&twice);
    twice.has_a = twice.has_d = true;
    twice.a = twice.d = 2;
    margen_dom_matrix* same = NULL;
    status = margen_dom_matrix_multiply_self(matrix, &twice, &same);
    double e = margen_dom_matrix_e(matrix);
    show_number("e", e);
    margen_dom_matrix_release(same);
    /* [example end] */
    show_finished();
    return status;
}

static margen_status dom_matrix_pre_multiply_self(margen_window* window)
{
    margen_dom_matrix* matrix = make_dom_matrix(window);
    margen_status status;
    /* [example DOMMatrix.preMultiplySelf] */
    margen_dom_matrix_init twice;
    margen_dom_matrix_init_default(&twice);
    twice.has_a = twice.has_d = true;
    twice.a = twice.d = 2;
    margen_dom_matrix* same = NULL;
    status = margen_dom_matrix_pre_multiply_self(matrix, &twice, &same);
    double e = margen_dom_matrix_e(matrix);
    show_number("e", e);
    margen_dom_matrix_release(same);
    /* [example end] */
    show_finished();
    return status;
}

static margen_status dom_matrix_read_only_multiply(margen_window* window)
{
    margen_dom_matrix_read_only* matrix = make_dom_matrix_read_only(window);
    margen_status status;
    /* [example DOMMatrixReadOnly.multiply] */
    margen_dom_matrix_init twice;
    margen_dom_matrix_init_default(&twice);
    twice.has_a = twice.has_d = true;
    twice.a = twice.d = 2;
    margen_dom_matrix* bigger = NULL;
    status = margen_dom_matrix_read_only_multiply(matrix, &twice, &bigger);
    double a = margen_dom_matrix_a(bigger);
    show_number("a", a);
    margen_dom_matrix_release(bigger);
    /* [example end] */
    show_finished();
    return status;
}

static margen_status dom_matrix_read_only_transform_point(margen_window* window)
{
    margen_dom_matrix_read_only* matrix = make_dom_matrix_read_only(window);
    margen_status status;
    /* [example DOMMatrixReadOnly.transformPoint] */
    margen_dom_point_init corner;
    margen_dom_point_init_default(&corner);
    corner.x = corner.y = 1;
    margen_dom_point* moved = NULL;
    status = margen_dom_matrix_read_only_transform_point(matrix, &corner, &moved);
    double x = margen_dom_point_x(moved);
    show_number("x", x);
    margen_dom_point_release(moved);
    /* [example end] */
    show_finished();
    return status;
}

static margen_status dom_point_from_point(margen_window* window)
{
    (void)window;
    margen_status status;
    /* [example DOMPoint.fromPoint] */
    margen_dom_point_init place;
    margen_dom_point_init_default(&place);
    place.x = 10;
    place.y = 20;
    margen_dom_point* point = NULL;
    status = margen_dom_point_from_point(&place, &point);
    double x = margen_dom_point_x(point);
    show_number("x", x);
    margen_dom_point_release(point);
    /* [example end] */
    show_finished();
    return status;
}

static margen_status dom_point_read_only_from_point(margen_window* window)
{
    (void)window;
    margen_status status;
    /* [example DOMPointReadOnly.fromPoint] */
    margen_dom_point_init place;
    margen_dom_point_init_default(&place);
    place.x = 10;
    place.y = 20;
    margen_dom_point_read_only* point = NULL;
    status = margen_dom_point_read_only_from_point(&place, &point);
    double x = margen_dom_point_read_only_x(point);
    show_number("x", x);
    margen_dom_point_read_only_release(point);
    /* [example end] */
    show_finished();
    return status;
}

static margen_status dom_point_read_only_matrix_transform(margen_window* window)
{
    margen_dom_point_read_only* point = make_dom_point_read_only(window);
    margen_status status;
    /* [example DOMPointReadOnly.matrixTransform] */
    margen_dom_matrix_init right;
    margen_dom_matrix_init_default(&right);
    right.has_e = true;
    right.e = 5;
    margen_dom_point* moved = NULL;
    status = margen_dom_point_read_only_matrix_transform(point, &right, &moved);
    double x = margen_dom_point_x(moved);
    show_number("x", x);
    margen_dom_point_release(moved);
    /* [example end] */
    show_finished();
    return status;
}

static margen_status dom_quad_constructor(margen_window* window)
{
    (void)window;
    margen_status status;
    /* [example DOMQuad.constructor] */
    margen_dom_point_init corners[4];
    for (int n = 0; n < 4; n++)
        margen_dom_point_init_default(&corners[n]);
    corners[0].x = corners[2].x = 50;
    corners[1].x = corners[2].y = 100;
    corners[1].y = corners[3].y = 50;
    margen_dom_quad* quad = NULL;
    status = margen_dom_quad_new(&corners[0], &corners[1], &corners[2], &corners[3], &quad);
    margen_dom_rect* around = NULL;
    status = margen_dom_quad_get_bounds(quad, &around);
    double width = margen_dom_rect_width(around);
    show_number("width", width);
    margen_dom_rect_release(around);
    margen_dom_quad_release(quad);
    /* [example end] */
    show_finished();
    return status;
}

static margen_status dom_quad_from_rect(margen_window* window)
{
    (void)window;
    margen_status status;
    /* [example DOMQuad.fromRect] */
    margen_dom_rect_init size;
    margen_dom_rect_init_default(&size);
    size.width = 100;
    size.height = 50;
    margen_dom_quad* quad = NULL;
    status = margen_dom_quad_from_rect(&size, &quad);
    margen_dom_rect* around = NULL;
    status = margen_dom_quad_get_bounds(quad, &around);
    double width = margen_dom_rect_width(around);
    show_number("width", width);
    margen_dom_rect_release(around);
    margen_dom_quad_release(quad);
    /* [example end] */
    show_finished();
    return status;
}

static margen_status dom_quad_from_quad(margen_window* window)
{
    (void)window;
    margen_status status;
    /* [example DOMQuad.fromQuad] */
    margen_dom_point_init right;
    margen_dom_point_init_default(&right);
    right.x = 100;
    margen_dom_quad_init corners;
    margen_dom_quad_init_default(&corners);
    corners.p2 = &right;
    margen_dom_quad* quad = NULL;
    status = margen_dom_quad_from_quad(&corners, &quad);
    margen_dom_rect* around = NULL;
    status = margen_dom_quad_get_bounds(quad, &around);
    double width = margen_dom_rect_width(around);
    show_number("width", width);
    margen_dom_rect_release(around);
    margen_dom_quad_release(quad);
    /* [example end] */
    show_finished();
    return status;
}

static margen_status dom_rect_from_rect(margen_window* window)
{
    (void)window;
    margen_status status;
    /* [example DOMRect.fromRect] */
    margen_dom_rect_init place;
    margen_dom_rect_init_default(&place);
    place.x = 10;
    place.width = 100;
    place.height = 50;
    margen_dom_rect* rect = NULL;
    status = margen_dom_rect_from_rect(&place, &rect);
    double right = margen_dom_rect_read_only_right(margen_dom_rect_as_dom_rect_read_only(rect));
    show_number("right", right);
    margen_dom_rect_release(rect);
    /* [example end] */
    show_finished();
    return status;
}

static margen_status dom_rect_read_only_from_rect(margen_window* window)
{
    (void)window;
    margen_status status;
    /* [example DOMRectReadOnly.fromRect] */
    margen_dom_rect_init place;
    margen_dom_rect_init_default(&place);
    place.x = 10;
    place.width = 100;
    place.height = 50;
    margen_dom_rect_read_only* rect = NULL;
    status = margen_dom_rect_read_only_from_rect(&place, &rect);
    double right = margen_dom_rect_read_only_right(rect);
    show_number("right", right);
    margen_dom_rect_read_only_release(rect);
    /* [example end] */
    show_finished();
    return status;
}

static margen_animation* first_animation(margen_element* element)
{
    margen_animation_array animations;
    check(margen_element_get_animations(element, NULL, &animations));
    if (!animations.len)
        stop("no animation");
    return animations.items[0];
}

static margen_css_animation* make_css_animation(margen_window* window)
{
    return margen_css_animation_downcast(margen_animation_as_event_target(first_animation(find(window, ".card"))));
}

static margen_css_transition* make_css_transition(margen_window* window)
{
    margen_element* price = find(window, ".price");
    check(margen_window_advance(window, 0));
    check(margen_element_set_attribute(price, margen_str_from_cstr("class"), margen_str_from_cstr("price sold")));
    check(margen_window_advance(window, 0));
    return margen_css_transition_downcast(margen_animation_as_event_target(first_animation(price)));
}

static margen_status element_animate(margen_window* window)
{
    margen_status status;
    margen_element* box = find(window, "#box");
    /* [example Element.animate] */
    margen_keyframe_property widths[2];
    margen_keyframe keyframes[2];
    for (size_t i = 0; i < 2; i++) {
        margen_keyframe_property_default(&widths[i]);
        widths[i].name = margen_str_from_cstr("width");
        widths[i].value = margen_str_from_cstr(i ? "200px" : "100px");
        margen_keyframe_default(&keyframes[i]);
        keyframes[i].properties = (margen_keyframe_property_slice) { &widths[i], 1 };
    }
    margen_f64_or_keyframe_animation_options time = { .tag = MARGEN_F64_OR_KEYFRAME_ANIMATION_OPTIONS_F64 };
    time.value.f64_value = 1000;
    margen_animation* animation = NULL;
    status = margen_element_animate(box, (margen_keyframe_slice) { keyframes, 2 }, &time, &animation);
    status = margen_window_advance(window, 500);
    margen_css_style_declaration* style = NULL;
    status = margen_window_get_computed_style(window, box, margen_str_from_cstr(NULL), &style);
    margen_string width;
    status = margen_css_style_declaration_get_property_value(style, margen_str_from_cstr("width"), &width);
    show_text("width", width);
    margen_string_free(width);
    margen_css_style_declaration_release(style);
    margen_animation_release(animation);
    /* [example end] */
    show_finished();
    return status;
}

static margen_status keyframe_effect_constructor(margen_window* window)
{
    margen_status status;
    margen_document* document = margen_window_document(window);
    margen_element* box = find(window, "#box");
    /* [example KeyframeEffect.constructor] */
    margen_keyframe_property widths[2];
    margen_keyframe keyframes[2];
    for (size_t i = 0; i < 2; i++) {
        margen_keyframe_property_default(&widths[i]);
        widths[i].name = margen_str_from_cstr("width");
        widths[i].value = margen_str_from_cstr(i ? "200px" : "100px");
        margen_keyframe_default(&keyframes[i]);
        keyframes[i].properties = (margen_keyframe_property_slice) { &widths[i], 1 };
    }
    margen_keyframe_effect_options timing;
    margen_keyframe_effect_options_default(&timing);
    timing.duration.tag = MARGEN_F64_OR_STRING_F64;
    timing.duration.value.f64_value = 1000;
    timing.iterations = 2;
    margen_f64_or_keyframe_effect_options options = { .tag = MARGEN_F64_OR_KEYFRAME_EFFECT_OPTIONS_KEYFRAME_EFFECT_OPTIONS };
    options.value.keyframe_effect_options = &timing;
    margen_keyframe_effect* effect = NULL;
    status = margen_keyframe_effect_new(document, box, (margen_keyframe_slice) { keyframes, 2 }, &options, &effect);
    margen_animation* animation = NULL;
    status = margen_animation_new(document, margen_keyframe_effect_as_animation_effect(effect), &animation);
    status = margen_animation_play(animation);
    status = margen_window_advance(window, 1500);
    margen_css_style_declaration* style = NULL;
    status = margen_window_get_computed_style(window, box, margen_str_from_cstr(NULL), &style);
    margen_string width;
    status = margen_css_style_declaration_get_property_value(style, margen_str_from_cstr("width"), &width);
    show_text("width", width);
    margen_string_free(width);
    margen_css_style_declaration_release(style);
    margen_animation_release(animation);
    margen_keyframe_effect_release(effect);
    /* [example end] */
    show_finished();
    return status;
}

static margen_status keyframe_effect_set_keyframes(margen_window* window)
{
    margen_status status;
    margen_element* box = find(window, "#box");
    margen_keyframe_effect* effect = margen_keyframe_effect_downcast(margen_animation_get_effect(make_animation(window)));
    /* [example KeyframeEffect.setKeyframes] */
    margen_keyframe_property widths[2];
    margen_keyframe keyframes[2];
    for (size_t i = 0; i < 2; i++) {
        margen_keyframe_property_default(&widths[i]);
        widths[i].name = margen_str_from_cstr("width");
        widths[i].value = margen_str_from_cstr(i ? "40px" : "0px");
        margen_keyframe_default(&keyframes[i]);
        keyframes[i].properties = (margen_keyframe_property_slice) { &widths[i], 1 };
    }
    status = margen_keyframe_effect_set_keyframes(effect, (margen_keyframe_slice) { keyframes, 2 });
    margen_css_style_declaration* style = NULL;
    status = margen_window_get_computed_style(window, box, margen_str_from_cstr(NULL), &style);
    margen_string width;
    status = margen_css_style_declaration_get_property_value(style, margen_str_from_cstr("width"), &width);
    show_text("width", width);
    margen_string_free(width);
    margen_css_style_declaration_release(style);
    /* [example end] */
    show_finished();
    return status;
}

static margen_status animation_effect_get_timing(margen_window* window)
{
    margen_status status;
    margen_animation_effect* effect = margen_animation_get_effect(make_animation(window));
    /* [example AnimationEffect.getTiming] */
    margen_effect_timing_result timing;
    status = margen_animation_effect_get_timing(effect, &timing);
    double iterations = timing.iterations;
    show_number("iterations", iterations);
    margen_effect_timing_result_clear(&timing);
    /* [example end] */
    show_finished();
    return status;
}

static margen_status animation_effect_get_computed_timing(margen_window* window)
{
    margen_status status;
    margen_animation_effect* effect = margen_animation_get_effect(make_animation(window));
    /* [example AnimationEffect.getComputedTiming] */
    margen_computed_effect_timing_result timing;
    status = margen_animation_effect_get_computed_timing(effect, &timing);
    margen_optional_f64 progress = timing.progress;
    show_maybe_number("progress", progress);
    margen_computed_effect_timing_result_clear(&timing);
    /* [example end] */
    show_finished();
    return status;
}

static margen_status animation_effect_update_timing(margen_window* window)
{
    margen_status status;
    margen_animation_effect* effect = margen_animation_get_effect(make_animation(window));
    /* [example AnimationEffect.updateTiming] */
    margen_f64_or_string duration = { .tag = MARGEN_F64_OR_STRING_F64 };
    duration.value.f64_value = 500;
    margen_optional_effect_timing timing;
    margen_optional_effect_timing_default(&timing);
    timing.duration = &duration;
    status = margen_animation_effect_update_timing(effect, &timing);
    margen_computed_effect_timing_result now;
    status = margen_animation_effect_get_computed_timing(effect, &now);
    margen_optional_f64 progress = now.progress;
    show_maybe_number("progress", progress);
    margen_computed_effect_timing_result_clear(&now);
    /* [example end] */
    show_finished();
    return status;
}

static const char page[] = "<link rel=stylesheet href='https://example.com/a.css'><h1>Hello</h1>";

/* [example Load.constructor] */
static void answer(void* user_data, const margen_load_request* request, margen_load_reply* reply)
{
    (void)user_data;
    char url[256] = "";
    margen_load_request_url(request, url, sizeof url);
    if (strcmp(url, "https://example.com/a.css") != 0) {
        margen_load_reply_send(reply, margen_load_response_new(404));
        return;
    }
    static const char css[] = "h1 { color: green }";
    margen_load_response* response = margen_load_response_new(200);
    margen_load_response_set_header(response, margen_str_from_cstr("Content-Type"), margen_str_from_cstr("text/css"));
    margen_load_response_set_body(response, (const uint8_t*)css, sizeof css - 1);
    margen_load_reply_send(reply, response);
}

static margen_status open_window(const char* html, margen_window** window)
{
    margen_load_hook* hook = margen_load_hook_new(answer, NULL, NULL);
    const margen_engine engines[] = { MARGEN_ENGINE_STYLE, MARGEN_ENGINE_LOAD };
    margen_window_init init;
    margen_window_init_default(&init);
    init.html = margen_str_from_cstr(html);
    init.engines = engines;
    init.engine_count = 2;
    init.load_hook = hook;
    margen_status status = margen_window_new(&init, window);
    margen_load_hook_release(hook); /* the window has its own reference */
    if (status == MARGEN_OK)
        status = margen_window_loaded(*window);
    return status;
}
/* [example end] */

static margen_string color_of_the_heading(margen_window* window)
{
    margen_element* heading = find(window, "h1");
    margen_css_style_declaration* style = NULL;
    margen_string color;
    check(margen_window_get_computed_style(window, heading, margen_str_from_cstr(NULL), &style));
    check(margen_css_style_declaration_get_property_value(style, margen_str_from_cstr("color"), &color));
    margen_css_style_declaration_release(style);
    margen_element_release(heading);
    return color;
}

static margen_status load_constructor(margen_window* unused)
{
    (void)unused;
    margen_window* window = NULL;
    check(open_window(page, &window));
    show_text("color", color_of_the_heading(window));
    margen_window_release(window);
    show_finished();
    return MARGEN_OK;
}

/* Opens the page with a hook, which it releases, and does not load it yet. */
static margen_window* open_with(margen_load_hook* hook)
{
    const margen_engine engines[] = { MARGEN_ENGINE_STYLE, MARGEN_ENGINE_LOAD };
    margen_window_init init;
    margen_window_init_default(&init);
    init.html = margen_str_from_cstr(page);
    init.engines = engines;
    init.engine_count = 2;
    init.load_hook = hook;
    margen_window* window = NULL;
    check(margen_window_new(&init, &window));
    margen_load_hook_release(hook);
    return window;
}

static bool is_complete(margen_window* window)
{
    margen_document* document = margen_window_document(window);
    bool complete = margen_document_get_ready_state(document) == MARGEN_DOCUMENT_READY_STATE_COMPLETE;
    margen_document_release(document);
    return complete;
}

static margen_status window_loaded(margen_window* unused)
{
    (void)unused;
    margen_window* window = open_with(margen_load_hook_new(answer, NULL, NULL));
    /* [example Window.loaded] */
    margen_status status = margen_window_loaded(window);
    /* [example end] */
    show_flag("complete", is_complete(window));
    margen_window_release(window);
    show_finished();
    return status;
}

static margen_status window_poll_loaded(margen_window* unused)
{
    (void)unused;
    margen_window* window = open_with(margen_load_hook_new(answer, NULL, NULL));
    /* [example Window.pollLoaded] */
    bool loaded = false;
    margen_status status = MARGEN_OK;
    while (status == MARGEN_OK && !loaded) {
        status = margen_window_poll_loaded(window, &loaded);
        /* your event loop's turn */
    }
    show_flag("loaded", loaded);
    /* [example end] */
    margen_window_release(window);
    show_finished();
    return status;
}

/* [example Window.eventTarget] */
static void on_load(void* user_data, margen_event* event)
{
    (void)event;
    *(bool*)user_data = true;
}

static margen_status watch_load(margen_window* window, bool* fired)
{
    margen_event_target* target = margen_window_event_target(window);
    margen_event_listener* listener = margen_event_listener_new(on_load, fired, NULL);
    margen_status status = margen_event_target_add_event_listener(target, margen_str_from_cstr("load"), listener, NULL);
    margen_event_listener_release(listener);
    margen_event_target_release(target);
    return status;
}
/* [example end] */

static margen_status window_event_target(margen_window* unused)
{
    (void)unused;
    margen_window* window = open_with(margen_load_hook_new(answer, NULL, NULL));
    bool fired = false;
    check(watch_load(window, &fired));
    check(margen_window_loaded(window));
    show_flag("fired", fired);
    margen_window_release(window);
    show_finished();
    return MARGEN_OK;
}

static margen_status controls_constructor(margen_window* unused)
{
    (void)unused;
    margen_status status;
    margen_load_hook* hook = margen_load_hook_new(answer, NULL, NULL);
    /* [example Controls.constructor] */
    margen_load_controls* controls = margen_load_controls_new(hook);
    const margen_str any = margen_str_from_cstr(NULL);
    status = margen_load_controls_allow(controls, any, margen_str_from_cstr("*.my-site.example"), any, -1);
    status = margen_load_controls_limit(controls, MARGEN_LOAD_LIMIT_REQUESTS, 100);
    margen_load_hook* controlled = margen_load_controls_hook(controls); /* for init.load_hook */
    /* [example end] */
    margen_window* window = open_with(controlled);
    check(margen_window_loaded(window));
    show_flag("loaded", margen_load_controls_log_loaded(controls, 0));
    margen_window_release(window);
    margen_load_controls_release(controls);
    margen_load_hook_release(hook);
    show_finished();
    return status;
}

static margen_status controls_log(margen_window* unused)
{
    (void)unused;
    margen_load_hook* hook = margen_load_hook_new(answer, NULL, NULL);
    margen_load_controls* controls = margen_load_controls_new(hook);
    margen_window* window = open_with(margen_load_controls_hook(controls));
    check(margen_window_loaded(window));
    /* [example Controls.log] */
    size_t count = margen_load_controls_log_count(controls);
    for (size_t i = 0; i < count; i++) {
        char url[256] = "";
        margen_load_controls_log_url(controls, i, url, sizeof url);
        printf("%s: %d\n", url, margen_load_controls_log_status(controls, i));
    }
    /* [example end] */
    margen_window_release(window);
    margen_load_controls_release(controls);
    margen_load_hook_release(hook);
    show_finished();
    return MARGEN_OK;
}

/* Loads the page and keeps every answer. */
static void record_page(margen_load_recording* recording)
{
    margen_load_hook* hook = margen_load_hook_new(answer, NULL, NULL);
    margen_load_controls* controls = margen_load_controls_new(hook);
    check(margen_load_controls_record(controls, recording));
    margen_window* window = open_with(margen_load_controls_hook(controls));
    check(margen_window_loaded(window));
    margen_window_release(window);
    margen_load_controls_release(controls);
    margen_load_hook_release(hook);
}

static margen_status recording_constructor(margen_window* unused)
{
    (void)unused;
    margen_status status;
    margen_load_hook* hook = margen_load_hook_new(answer, NULL, NULL);
    margen_load_controls* controls = margen_load_controls_new(hook);
    /* [example Recording.constructor] */
    margen_load_recording* recording = margen_load_recording_new();
    status = margen_load_controls_record(controls, recording);
    /* [example end] */
    margen_load_recording_release(recording);
    margen_load_controls_release(controls);
    margen_load_hook_release(hook);
    show_finished();
    return status;
}

static margen_status recording_save(margen_window* unused)
{
    (void)unused;
    margen_load_recording* recording = margen_load_recording_new();
    record_page(recording);
    /* [example Recording.save] */
    size_t size = margen_load_recording_save(recording, NULL, 0);
    uint8_t* bytes = malloc(size);
    margen_load_recording_save(recording, bytes, size);
    /* [example end] */
    show_flag("saved", size > 0);
    free(bytes);
    margen_load_recording_release(recording);
    show_finished();
    return MARGEN_OK;
}

static margen_status recording_load(margen_window* unused)
{
    (void)unused;
    margen_status status;
    margen_load_recording* recorded = margen_load_recording_new();
    record_page(recorded);
    size_t size = margen_load_recording_save(recorded, NULL, 0);
    uint8_t* bytes = malloc(size);
    margen_load_recording_save(recorded, bytes, size);
    /* [example Recording.load] */
    margen_load_recording* recording = NULL;
    status = margen_load_recording_load(bytes, size, &recording);
    size_t answers = margen_load_recording_count(recording);
    show_whole("answers", answers);
    margen_load_recording_release(recording);
    /* [example end] */
    free(bytes);
    margen_load_recording_release(recorded);
    show_finished();
    return status;
}

static margen_status recording_replay(margen_window* unused)
{
    (void)unused;
    margen_load_recording* recording = margen_load_recording_new();
    record_page(recording);
    /* [example Recording.replay] */
    margen_load_hook* replay = margen_load_recording_replay(recording); /* for init.load_hook */
    /* [example end] */
    margen_window* window = open_with(replay);
    check(margen_window_loaded(window));
    show_text("color", color_of_the_heading(window));
    margen_window_release(window);
    margen_load_recording_release(recording);
    show_finished();
    return MARGEN_OK;
}

static margen_status cache_constructor(margen_window* unused)
{
    (void)unused;
    margen_status status;
    margen_load_hook* hook = margen_load_hook_new(answer, NULL, NULL);
    margen_load_controls* controls = margen_load_controls_new(hook);
    /* [example Cache.constructor] */
    margen_load_cache* cache = margen_load_cache_new(10000000);
    status = margen_load_controls_cache(controls, cache);
    /* [example end] */
    margen_window* window = open_with(margen_load_controls_hook(controls));
    check(margen_window_loaded(window));
    show_whole("responses", margen_load_cache_count(cache));
    margen_window_release(window);
    margen_load_cache_release(cache);
    margen_load_controls_release(controls);
    margen_load_hook_release(hook);
    show_finished();
    return status;
}

static margen_status svg_path_element_set_path_data(margen_window* window)
{
    margen_status status;
    margen_svg_path_element* path = make_svg_path_element(window);
    /* [example SVGPathElement.setPathData] */
    static const double start[] = { 0, 0 }, end[] = { 10, 5 };
    margen_svg_path_segment line[2];
    margen_svg_path_segment_default(&line[0]);
    line[0].type = margen_str_from_cstr("M");
    line[0].values = (margen_f64_slice) { start, 2 };
    margen_svg_path_segment_default(&line[1]);
    line[1].type = margen_str_from_cstr("L");
    line[1].values = (margen_f64_slice) { end, 2 };
    status = margen_svg_path_element_set_path_data(path, (margen_svg_path_segment_slice) { line, 2 });
    margen_svg_path_segment_array commands;
    status = margen_svg_path_element_get_path_data(path, NULL, &commands);
    show_count("commands", commands.len);
    margen_svg_path_segment_array_free(commands);
    /* [example end] */
    show_finished();
    return status;
}

static margen_status svg_path_element_get_path_segment_at_length(margen_window* window)
{
    margen_status status;
    margen_svg_path_element* path = make_svg_path_element(window);
    /* [example SVGPathElement.getPathSegmentAtLength] */
    margen_svg_path_segment_result command;
    status = margen_svg_path_element_get_path_segment_at_length(path, 25, &command);
    show_text("letter", command.type);
    margen_svg_path_segment_result_clear(&command);
    /* [example end] */
    show_finished();
    return status;
}

# The examples that every language writes in its own way: settings, functions and values of more than one kind.


def make_mutation_observer(window):
    fruit = window.document.query_selector("#list")
    observer = MutationObserver(window.document, lambda records, observer: None)
    observer.observe(fruit, attributes=True, attribute_old_value=True)
    fruit.set_attribute("class", "short")
    return observer


def make_mutation_record(window):
    return make_mutation_observer(window).take_records()[0]


def make_form_data_event(window):
    return FormDataEvent("formdata", form_data=make_form_data(window))


def make_radio_node_list(window):
    return make_html_form_element(window).elements.named_item("size")


def abort_signal_any(window):
    document = window.document
    # [example AbortSignal.any]
    user = AbortController(document)
    page = AbortController(document)
    either = AbortSignal.any(document, [user.signal, page.signal])
    stopped = either.aborted
    show_flag("stopped", stopped)
    # [example end]
    show_finished()


def abort_controller_constructor(window):
    document = window.document
    # [example AbortController.constructor]
    controller = AbortController(document)
    stopped = controller.signal.aborted
    show_flag("stopped", stopped)
    # [example end]
    show_finished()


def css_escape(window):
    # [example CSS.escape]
    name = CSS.escape("2 lemons")
    show_text("name", name)
    # [example end]
    show_finished()


def css_supports(window):
    document = window.document
    # [example CSS.supports]
    yes = CSS.supports(document, "display", "grid")
    show_flag("yes", yes)
    # [example end]
    show_finished()


def css_register_property(window):
    document = window.document
    # [example CSS.registerProperty]
    CSS.register_property(document, {
        "name": "--ripeness",
        "syntax": "<number>",
        "inherits": True,
        "initial_value": "1",
    })
    # [example end]
    show_finished()


def element_attach_shadow(window):
    host = window.document.query_selector("#host")
    # [example Element.attachShadow]
    root = host.attach_shadow({"mode": "open"})
    root.text_content = "Hello"
    text = root.text_content
    show_text("text", text)
    # [example end]
    show_finished()


def event_target_add_event_listener(window):
    button = make_event_target(window)
    # [example EventTarget.addEventListener]
    def on_click(event):
        print(event.type)

    button.add_event_listener("click", on_click)
    button.dispatch_event(Event("click"))
    # [example end]
    show_finished()


def event_target_remove_event_listener(window):
    button = make_event_target(window)
    # [example EventTarget.removeEventListener]
    def on_click(event):
        print("never printed")

    button.add_event_listener("click", on_click)
    button.remove_event_listener("click", on_click)
    button.dispatch_event(Event("click"))
    # [example end]
    show_finished()


def form_data_event_constructor(window):
    data = make_form_data(window)
    # [example FormDataEvent.constructor]
    event = FormDataEvent("formdata", form_data=data)
    known = event.form_data.has("email")
    show_flag("known", known)
    # [example end]
    show_finished()


def html_element_hidden(window):
    element = make_html_element(window)
    # [example HTMLElement.hidden]
    element.hidden = True
    hidden = element.has_attribute("hidden")
    show_flag("hidden", hidden)
    # [example end]
    show_finished()


def html_form_controls_collection_named_item(window):
    controls = make_html_form_element(window).elements
    # [example HTMLFormControlsCollection.namedItem]
    size = controls.named_item("size").value
    show_text("size", size)
    # [example end]
    show_finished()


def html_form_element_named_item(window):
    form = make_html_form_element(window)
    # [example HTMLFormElement.namedItem]
    email = form.named_item("email").value
    show_text("email", email)
    # [example end]
    show_finished()


def html_options_collection_add(window):
    document = window.document
    options = make_html_select_element(window).options
    # [example HTMLOptionsCollection.add]
    options.add(document.create_element("option"))
    count = options.length
    show_whole("count", count)
    # [example end]
    show_finished()


def html_select_element_add(window):
    document = window.document
    select = make_html_select_element(window)
    # [example HTMLSelectElement.add]
    select.add(document.create_element("option"))
    count = select.length
    show_whole("count", count)
    # [example end]
    show_finished()


def mutation_observer_constructor(window):
    document = window.document
    # [example MutationObserver.constructor]
    def on_change(records, observer):
        print(len(records), "changes")

    observer = MutationObserver(document, on_change)
    # [example end]
    show_finished()


def mutation_observer_observe(window):
    document = window.document
    fruit = document.query_selector("#list")
    # [example MutationObserver.observe]
    observer = MutationObserver(document, lambda records, observer: None)
    observer.observe(fruit, child_list=True)
    fruit.append_child(document.create_element("li"))
    changes = observer.take_records()
    show_count("changes", changes)
    # [example end]
    show_finished()


def static_range_constructor(window):
    fruit = window.document.query_selector("#list")
    # [example StaticRange.constructor]
    span = StaticRange(
        start_container=fruit,
        start_offset=0,
        end_container=fruit,
        end_offset=2,
    )
    end = span.end_offset
    show_whole("end", end)
    # [example end]
    show_finished()


def window_constructor(window):
    # [example Window.constructor]
    window = Window(html="<p>Hello</p>", width=800)
    width = window.inner_width
    show_whole("width", width)
    # [example end]
    show_finished()


def window_has_engine(window):
    # [example Window.hasEngine]
    styled = window.has_engine(Style)
    show_flag("styled", styled)
    # [example end]
    show_finished()


def window_close(window):
    # [example Window.close]
    title = window.document.query_selector("h1")
    window.close()
    text = title.text_content
    show_text("text", text)
    # [example end]
    show_finished()


def window_closed(window):
    # [example Window.closed]
    with Window(html="<p>Hello</p>") as window:
        before = window.closed
    after = window.closed
    show_flag("before", before)
    show_flag("after", after)
    # [example end]
    show_finished()


def window_batch(window):
    # [example Window.batch]
    def fill(document):
        fruit = document.query_selector("#list")
        for number in range(100):
            fruit.append_child(document.create_element("li"))
        return fruit.child_element_count

    count = window.batch(fill)
    show_whole("count", count)
    # [example end]
    show_finished()


def dom_matrix_constructor(window):
    document = window.document
    # [example DOMMatrix.constructor]
    matrix = DOMMatrix(document, "rotate(90deg)")
    b = matrix.b
    show_number("b", b)
    # [example end]
    show_finished()


def dom_matrix_from_matrix(window):
    # [example DOMMatrix.fromMatrix]
    matrix = DOMMatrix.from_matrix(e=10, f=20)
    e = matrix.e
    show_number("e", e)
    # [example end]
    show_finished()


def dom_matrix_read_only_constructor(window):
    document = window.document
    # [example DOMMatrixReadOnly.constructor]
    matrix = DOMMatrixReadOnly(document, "rotate(90deg)")
    b = matrix.b
    show_number("b", b)
    # [example end]
    show_finished()


def dom_matrix_read_only_from_matrix(window):
    # [example DOMMatrixReadOnly.fromMatrix]
    matrix = DOMMatrixReadOnly.from_matrix(e=10, f=20)
    e = matrix.e
    show_number("e", e)
    # [example end]
    show_finished()


def dom_matrix_multiply_self(window):
    matrix = make_dom_matrix(window)
    # [example DOMMatrix.multiplySelf]
    matrix.multiply_self(a=2, d=2)
    e = matrix.e
    show_number("e", e)
    # [example end]
    show_finished()


def dom_matrix_pre_multiply_self(window):
    matrix = make_dom_matrix(window)
    # [example DOMMatrix.preMultiplySelf]
    matrix.pre_multiply_self(a=2, d=2)
    e = matrix.e
    show_number("e", e)
    # [example end]
    show_finished()


def dom_matrix_read_only_multiply(window):
    matrix = make_dom_matrix_read_only(window)
    # [example DOMMatrixReadOnly.multiply]
    bigger = matrix.multiply(a=2, d=2)
    a = bigger.a
    show_number("a", a)
    # [example end]
    show_finished()


def dom_matrix_read_only_transform_point(window):
    matrix = make_dom_matrix_read_only(window)
    # [example DOMMatrixReadOnly.transformPoint]
    moved = matrix.transform_point(x=1, y=1)
    x = moved.x
    show_number("x", x)
    # [example end]
    show_finished()


def dom_point_from_point(window):
    # [example DOMPoint.fromPoint]
    point = DOMPoint.from_point(x=10, y=20)
    x = point.x
    show_number("x", x)
    # [example end]
    show_finished()


def dom_point_read_only_from_point(window):
    # [example DOMPointReadOnly.fromPoint]
    point = DOMPointReadOnly.from_point(x=10, y=20)
    x = point.x
    show_number("x", x)
    # [example end]
    show_finished()


def dom_point_read_only_matrix_transform(window):
    point = make_dom_point_read_only(window)
    # [example DOMPointReadOnly.matrixTransform]
    moved = point.matrix_transform(e=5)
    x = moved.x
    show_number("x", x)
    # [example end]
    show_finished()


def dom_quad_constructor(window):
    # [example DOMQuad.constructor]
    quad = DOMQuad({"x": 50}, {"x": 100, "y": 50}, {"x": 50, "y": 100}, {"y": 50})
    width = quad.get_bounds().width
    show_number("width", width)
    # [example end]
    show_finished()


def dom_quad_from_rect(window):
    # [example DOMQuad.fromRect]
    quad = DOMQuad.from_rect(width=100, height=50)
    width = quad.get_bounds().width
    show_number("width", width)
    # [example end]
    show_finished()


def dom_quad_from_quad(window):
    # [example DOMQuad.fromQuad]
    quad = DOMQuad.from_quad(p2={"x": 100}, p3={"x": 100, "y": 50})
    width = quad.get_bounds().width
    show_number("width", width)
    # [example end]
    show_finished()


def dom_rect_from_rect(window):
    # [example DOMRect.fromRect]
    rect = DOMRect.from_rect(x=10, width=100, height=50)
    right = rect.right
    show_number("right", right)
    # [example end]
    show_finished()


def dom_rect_read_only_from_rect(window):
    # [example DOMRectReadOnly.fromRect]
    rect = DOMRectReadOnly.from_rect(x=10, width=100, height=50)
    right = rect.right
    show_number("right", right)
    # [example end]
    show_finished()

def make_css_animation(window):
    return window.document.query_selector(".card").get_animations()[0]


def make_css_transition(window):
    price = window.document.query_selector(".price")
    window.advance(0)
    price.class_list.add("sold")
    window.advance(0)
    return price.get_animations()[0]


def element_animate(window):
    box = window.document.query_selector("#box")
    # [example Element.animate]
    animation = box.animate([{"width": "100px"}, {"width": "200px"}], 1000)
    window.advance(500)
    width = window.get_computed_style(box).get_property_value("width")
    show_text("width", width)
    # [example end]
    show_finished()


def keyframe_effect_constructor(window):
    box = window.document.query_selector("#box")
    # [example KeyframeEffect.constructor]
    effect = KeyframeEffect(window.document, box, [{"width": "100px"}, {"width": "200px"}], duration=1000, iterations=2)
    animation = Animation(window.document, effect)
    animation.play()
    window.advance(1500)
    width = window.get_computed_style(box).get_property_value("width")
    show_text("width", width)
    # [example end]
    show_finished()


def keyframe_effect_set_keyframes(window):
    box = window.document.query_selector("#box")
    effect = make_animation(window).effect
    # [example KeyframeEffect.setKeyframes]
    effect.set_keyframes([{"width": "0px"}, {"width": "40px"}])
    width = window.get_computed_style(box).get_property_value("width")
    show_text("width", width)
    # [example end]
    show_finished()


def animation_effect_get_timing(window):
    effect = make_animation(window).effect
    # [example AnimationEffect.getTiming]
    timing = effect.get_timing()
    duration = timing["duration"]
    show_number("duration", duration)
    # [example end]
    show_finished()


def animation_effect_get_computed_timing(window):
    effect = make_animation(window).effect
    # [example AnimationEffect.getComputedTiming]
    timing = effect.get_computed_timing()
    progress = timing["progress"]
    show_number("progress", progress)
    # [example end]
    show_finished()


def animation_effect_update_timing(window):
    effect = make_animation(window).effect
    # [example AnimationEffect.updateTiming]
    effect.update_timing(duration=500)
    progress = effect.get_computed_timing()["progress"]
    show_number("progress", progress)
    # [example end]
    show_finished()


def svg_path_element_set_path_data(window):
    path = make_svg_path_element(window)
    # [example SVGPathElement.setPathData]
    path.set_path_data([{"type": "M", "values": [0, 0]}, {"type": "L", "values": [10, 5]}])
    commands = path.get_path_data()
    show_count("commands", commands)
    # [example end]
    show_finished()


def svg_path_element_get_path_segment_at_length(window):
    path = make_svg_path_element(window)
    # [example SVGPathElement.getPathSegmentAtLength]
    command = path.get_path_segment_at_length(25)
    letter = command["type"]
    show_text("letter", letter)
    # [example end]
    show_finished()

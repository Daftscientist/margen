// The examples that every language writes in its own way: settings, functions and values of more than one kind.

fn make_mutation_observer(window: &Window) -> Result<MutationObserver, DomException> {
    let list = window.document().query_selector("#list")?.expect("an object");
    let observer = MutationObserver::new(&window.document(), |_, _| {})?;
    observer.observe(&list, Some(&MutationObserverInit { attributes: Some(true), attribute_old_value: Some(true), ..Default::default() }))?;
    list.set_attribute("class", "short")?;
    Ok(observer)
}

fn make_mutation_record(window: &Window) -> Result<MutationRecord, DomException> {
    Ok(make_mutation_observer(window)?.take_records()?.remove(0))
}


fn make_form_data_event(window: &Window) -> Result<FormDataEvent, DomException> {
    FormDataEvent::new("formdata", &FormDataEventInit { form_data: Some(make_form_data(window)?), ..Default::default() })
}

fn make_radio_node_list(window: &Window) -> Result<RadioNodeList, DomException> {
    match make_html_form_element(window)?.elements().named_item("size")? {
        Some(RadioNodeListOrElement::RadioNodeList(list)) => Ok(list),
        _ => panic!("no such object"),
    }
}

fn abort_signal_any(window: &Window) -> Result<(), DomException> {
    let document = window.document();
    // [example AbortSignal.any]
    let user = AbortController::new(&document)?;
    let page = AbortController::new(&document)?;
    let either = AbortSignal::any(&document, &[&user.signal(), &page.signal()])?;
    let stopped = either.aborted();
    show_flag("stopped", stopped);
    // [example end]
    show_finished();
    Ok(())
}

fn abort_controller_constructor(window: &Window) -> Result<(), DomException> {
    let document = window.document();
    // [example AbortController.constructor]
    let controller = AbortController::new(&document)?;
    let stopped = controller.signal().aborted();
    show_flag("stopped", stopped);
    // [example end]
    show_finished();
    Ok(())
}

fn css_escape(_: &Window) -> Result<(), DomException> {
    // [example CSS.escape]
    let name = Css::escape("2 lemons")?;
    show_text("name", &name);
    // [example end]
    show_finished();
    Ok(())
}

fn css_supports(window: &Window) -> Result<(), DomException> {
    let document = window.document();
    // [example CSS.supports]
    let yes = Css::supports(&document, "display", "grid")?;
    show_flag("yes", yes);
    // [example end]
    show_finished();
    Ok(())
}

fn css_register_property(window: &Window) -> Result<(), DomException> {
    let document = window.document();
    // [example CSS.registerProperty]
    Css::register_property(&document, &DomcssCustomPropertyDescriptor {
        name: "--ripeness".into(),
        syntax: "<number>".into(),
        inherits: true,
        initial_value: Some("1".into()),
    })?;
    // [example end]
    show_finished();
    Ok(())
}

fn element_attach_shadow(window: &Window) -> Result<(), DomException> {
    let host = window.document().query_selector("#host")?.expect("an object");
    // [example Element.attachShadow]
    let root = host.attach_shadow(&ShadowRootInit { mode: ShadowRootMode::Open, ..Default::default() })?;
    root.append(&[NodeOrString::String("Hello".into())])?;
    let text = root.text_content();
    show_maybe_text("text", &text);
    // [example end]
    show_finished();
    Ok(())
}

fn event_listener_constructor(window: &Window) -> Result<(), DomException> {
    let button = make_event_target(window)?;
    // [example EventListener.constructor]
    let listener = EventListener::new(|event| println!("{}", event.type_()));
    button.add_event_listener("click", Some(&listener), None)?;
    button.dispatch_event(&Event::new("click", None)?)?;
    // [example end]
    show_finished();
    Ok(())
}

fn event_target_add_event_listener(window: &Window) -> Result<(), DomException> {
    let button = make_event_target(window)?;
    // [example EventTarget.addEventListener]
    let listener = EventListener::new(|event| println!("{}", event.type_()));
    button.add_event_listener("click", Some(&listener), None)?;
    button.dispatch_event(&Event::new("click", None)?)?;
    // [example end]
    show_finished();
    Ok(())
}

fn event_target_remove_event_listener(window: &Window) -> Result<(), DomException> {
    let button = make_event_target(window)?;
    // [example EventTarget.removeEventListener]
    let listener = EventListener::new(|_| println!("never printed"));
    button.add_event_listener("click", Some(&listener), None)?;
    button.remove_event_listener("click", Some(&listener), None)?;
    button.dispatch_event(&Event::new("click", None)?)?;
    // [example end]
    show_finished();
    Ok(())
}

fn form_data_event_constructor(window: &Window) -> Result<(), DomException> {
    let data = make_form_data(window)?;
    // [example FormDataEvent.constructor]
    let init = FormDataEventInit { form_data: Some(data), ..Default::default() };
    let event = FormDataEvent::new("formdata", &init)?;
    let known = event.form_data().has("email")?;
    show_flag("known", known);
    // [example end]
    show_finished();
    Ok(())
}

fn html_element_hidden(window: &Window) -> Result<(), DomException> {
    let element = make_html_element(window)?;
    // [example HTMLElement.hidden]
    element.set_hidden(Some(&BoolOrF64orString::Bool(true)))?;
    let hidden = element.has_attribute("hidden")?;
    show_flag("hidden", hidden);
    // [example end]
    show_finished();
    Ok(())
}

fn html_form_controls_collection_named_item(window: &Window) -> Result<(), DomException> {
    let controls = make_html_form_element(window)?.elements();
    // [example HTMLFormControlsCollection.namedItem]
    match controls.named_item("size")? {
        Some(RadioNodeListOrElement::RadioNodeList(buttons)) => println!("{}", buttons.value()),
        Some(RadioNodeListOrElement::Element(control)) => println!("{}", control.id()),
        None => println!("no such control"),
    }
    // [example end]
    show_finished();
    Ok(())
}

fn html_form_element_named_item(window: &Window) -> Result<(), DomException> {
    let form = make_html_form_element(window)?;
    // [example HTMLFormElement.namedItem]
    match form.named_item("email")? {
        Some(RadioNodeListOrElement::RadioNodeList(buttons)) => println!("{}", buttons.value()),
        Some(RadioNodeListOrElement::Element(control)) => println!("{}", control.id()),
        None => println!("no such control"),
    }
    // [example end]
    show_finished();
    Ok(())
}

fn html_options_collection_add(window: &Window) -> Result<(), DomException> {
    let document = window.document();
    let options = make_html_select_element(window)?.options();
    // [example HTMLOptionsCollection.add]
    let element = document.create_element("option", None)?;
    let option = HtmlOptionElement::downcast(&element).unwrap();
    options.add(&HtmlOptionElementOrHtmlOptGroupElement::HtmlOptionElement(option), None)?;
    let count = options.length();
    show_whole("count", count);
    // [example end]
    show_finished();
    Ok(())
}

fn html_select_element_add(window: &Window) -> Result<(), DomException> {
    let document = window.document();
    let select = make_html_select_element(window)?;
    // [example HTMLSelectElement.add]
    let element = document.create_element("option", None)?;
    let option = HtmlOptionElement::downcast(&element).unwrap();
    select.add(&HtmlOptionElementOrHtmlOptGroupElement::HtmlOptionElement(option), None)?;
    let count = select.length();
    show_whole("count", count);
    // [example end]
    show_finished();
    Ok(())
}

fn mutation_observer_constructor(window: &Window) -> Result<(), DomException> {
    let document = window.document();
    // [example MutationObserver.constructor]
    let observer = MutationObserver::new(&document, |records, _| println!("{} changes", records.len()))?;
    // [example end]
    show_nothing(observer);
    show_finished();
    Ok(())
}

fn mutation_observer_observe(window: &Window) -> Result<(), DomException> {
    let document = window.document();
    let list = document.query_selector("#list")?.expect("an object");
    // [example MutationObserver.observe]
    let observer = MutationObserver::new(&document, |_, _| {})?;
    observer.observe(&list, Some(&MutationObserverInit { child_list: true, ..Default::default() }))?;
    list.append(&[NodeOrString::String("Lime".into())])?;
    let changes = observer.take_records()?;
    show_count("changes", changes.len());
    // [example end]
    show_finished();
    Ok(())
}

fn static_range_constructor(window: &Window) -> Result<(), DomException> {
    let list = window.document().query_selector("#list")?.expect("an object");
    // [example StaticRange.constructor]
    let range = StaticRange::new(&StaticRangeInit {
        start_container: Some(Node::clone(&list)),
        start_offset: 0,
        end_container: Some(Node::clone(&list)),
        end_offset: 2,
    })?;
    let end = range.end_offset();
    show_whole("end", end);
    // [example end]
    show_finished();
    Ok(())
}

fn window_constructor(_: &Window) -> Result<(), DomException> {
    // [example Window.constructor]
    let window = Window::new(WindowInit { html: Some("<p>Hello</p>".into()), width: 800, ..Default::default() })?;
    let width = window.inner_width();
    show_whole("width", width);
    // [example end]
    show_finished();
    Ok(())
}

fn window_has_engine(window: &Window) -> Result<(), DomException> {
    // [example Window.hasEngine]
    let styled = window.has_engine(Engine::Style);
    show_flag("styled", styled);
    // [example end]
    show_finished();
    Ok(())
}

fn window_batch(window: &Window) -> Result<(), DomException> {
    // [example Window.batch]
    let count = window.batch(|document| {
        let list = document.query_selector("#list")?.unwrap();
        for _ in 0..100 {
            let item = document.create_element("li", None)?;
            list.append_child(&item)?;
        }
        Ok::<_, DomException>(list.child_element_count())
    })??;
    show_whole("count", count);
    // [example end]
    show_finished();
    Ok(())
}

fn dom_matrix_constructor(window: &Window) -> Result<(), DomException> {
    let document = window.document();
    // [example DOMMatrix.constructor]
    let css = StringOrF64sequence::String("rotate(90deg)".into());
    let matrix = DomMatrix::new(&document, Some(&css))?;
    let b = matrix.b();
    show_number("b", b);
    // [example end]
    show_finished();
    Ok(())
}

fn dom_matrix_from_matrix(_: &Window) -> Result<(), DomException> {
    // [example DOMMatrix.fromMatrix]
    let numbers = DomMatrixInit { e: Some(10.0), f: Some(20.0), ..Default::default() };
    let matrix = DomMatrix::from_matrix(Some(&numbers))?;
    let e = matrix.e();
    show_number("e", e);
    // [example end]
    show_finished();
    Ok(())
}

fn dom_matrix_read_only_constructor(window: &Window) -> Result<(), DomException> {
    let document = window.document();
    // [example DOMMatrixReadOnly.constructor]
    let css = StringOrF64sequence::String("rotate(90deg)".into());
    let matrix = DomMatrixReadOnly::new(&document, Some(&css))?;
    let b = matrix.b();
    show_number("b", b);
    // [example end]
    show_finished();
    Ok(())
}

fn dom_matrix_read_only_from_matrix(_: &Window) -> Result<(), DomException> {
    // [example DOMMatrixReadOnly.fromMatrix]
    let numbers = DomMatrixInit { e: Some(10.0), f: Some(20.0), ..Default::default() };
    let matrix = DomMatrixReadOnly::from_matrix(Some(&numbers))?;
    let e = matrix.e();
    show_number("e", e);
    // [example end]
    show_finished();
    Ok(())
}

fn dom_matrix_multiply_self(window: &Window) -> Result<(), DomException> {
    let matrix = make_dom_matrix(window)?;
    // [example DOMMatrix.multiplySelf]
    let twice = DomMatrixInit { a: Some(2.0), d: Some(2.0), ..Default::default() };
    matrix.multiply_self(Some(&twice))?;
    let e = matrix.e();
    show_number("e", e);
    // [example end]
    show_finished();
    Ok(())
}

fn dom_matrix_pre_multiply_self(window: &Window) -> Result<(), DomException> {
    let matrix = make_dom_matrix(window)?;
    // [example DOMMatrix.preMultiplySelf]
    let twice = DomMatrixInit { a: Some(2.0), d: Some(2.0), ..Default::default() };
    matrix.pre_multiply_self(Some(&twice))?;
    let e = matrix.e();
    show_number("e", e);
    // [example end]
    show_finished();
    Ok(())
}

fn dom_matrix_read_only_multiply(window: &Window) -> Result<(), DomException> {
    let matrix = make_dom_matrix_read_only(window)?;
    // [example DOMMatrixReadOnly.multiply]
    let twice = DomMatrixInit { a: Some(2.0), d: Some(2.0), ..Default::default() };
    let bigger = matrix.multiply(Some(&twice))?;
    let a = bigger.a();
    show_number("a", a);
    // [example end]
    show_finished();
    Ok(())
}

fn dom_matrix_read_only_transform_point(window: &Window) -> Result<(), DomException> {
    let matrix = make_dom_matrix_read_only(window)?;
    // [example DOMMatrixReadOnly.transformPoint]
    let corner = DomPointInit { x: 1.0, y: 1.0, ..Default::default() };
    let moved = matrix.transform_point(Some(&corner))?;
    let x = moved.x();
    show_number("x", x);
    // [example end]
    show_finished();
    Ok(())
}

fn dom_point_from_point(_: &Window) -> Result<(), DomException> {
    // [example DOMPoint.fromPoint]
    let point = DomPoint::from_point(Some(&DomPointInit { x: 10.0, y: 20.0, ..Default::default() }))?;
    let x = point.x();
    show_number("x", x);
    // [example end]
    show_finished();
    Ok(())
}

fn dom_point_read_only_from_point(_: &Window) -> Result<(), DomException> {
    // [example DOMPointReadOnly.fromPoint]
    let point = DomPointReadOnly::from_point(Some(&DomPointInit { x: 10.0, y: 20.0, ..Default::default() }))?;
    let x = point.x();
    show_number("x", x);
    // [example end]
    show_finished();
    Ok(())
}

fn dom_point_read_only_matrix_transform(window: &Window) -> Result<(), DomException> {
    let point = make_dom_point_read_only(window)?;
    // [example DOMPointReadOnly.matrixTransform]
    let right = DomMatrixInit { e: Some(5.0), ..Default::default() };
    let moved = point.matrix_transform(Some(&right))?;
    let x = moved.x();
    show_number("x", x);
    // [example end]
    show_finished();
    Ok(())
}

fn dom_quad_constructor(_: &Window) -> Result<(), DomException> {
    // [example DOMQuad.constructor]
    let at = |x, y| DomPointInit { x, y, ..Default::default() };
    let quad = DomQuad::new(Some(&at(50.0, 0.0)), Some(&at(100.0, 50.0)), Some(&at(50.0, 100.0)), Some(&at(0.0, 50.0)))?;
    let width = quad.get_bounds()?.width();
    show_number("width", width);
    // [example end]
    show_finished();
    Ok(())
}

fn dom_quad_from_rect(_: &Window) -> Result<(), DomException> {
    // [example DOMQuad.fromRect]
    let size = DomRectInit { width: 100.0, height: 50.0, ..Default::default() };
    let quad = DomQuad::from_rect(Some(&size))?;
    let width = quad.get_bounds()?.width();
    show_number("width", width);
    // [example end]
    show_finished();
    Ok(())
}

fn dom_quad_from_quad(_: &Window) -> Result<(), DomException> {
    // [example DOMQuad.fromQuad]
    let right = DomPointInit { x: 100.0, ..Default::default() };
    let quad = DomQuad::from_quad(Some(&DomQuadInit { p2: Some(Box::new(right)), ..Default::default() }))?;
    let width = quad.get_bounds()?.width();
    show_number("width", width);
    // [example end]
    show_finished();
    Ok(())
}

fn dom_rect_from_rect(_: &Window) -> Result<(), DomException> {
    // [example DOMRect.fromRect]
    let place = DomRectInit { x: 10.0, width: 100.0, height: 50.0, ..Default::default() };
    let rect = DomRect::from_rect(Some(&place))?;
    let right = rect.right();
    show_number("right", right);
    // [example end]
    show_finished();
    Ok(())
}

fn dom_rect_read_only_from_rect(_: &Window) -> Result<(), DomException> {
    // [example DOMRectReadOnly.fromRect]
    let place = DomRectInit { x: 10.0, width: 100.0, height: 50.0, ..Default::default() };
    let rect = DomRectReadOnly::from_rect(Some(&place))?;
    let right = rect.right();
    show_number("right", right);
    // [example end]
    show_finished();
    Ok(())
}

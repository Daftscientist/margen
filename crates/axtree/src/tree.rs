//! The accessibility tree of a document (see the crate documentation).

use alloc::{string::String, vec::Vec};
use core::ffi::{c_char, c_int};

use domtree::{Document, Node};
use margen_wtf::engine::NativePtr;

use crate::sys;

/// Runs `job` on the engine thread, after the render layer is registered.
fn run<T: Send>(job: impl FnOnce() -> T + Send) -> T {
    rendertree::RENDER_LAYER.run(job)
}

/// Why a document's accessibility tree could not be built.
#[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub enum BuildError {
    /// The document has no render tree, which says what is displayed. Build one first ([`rendertree::RenderTree::build`]).
    NoRenderTree,
    /// A page shows the document, and owns its accessibility tree.
    HasPage,
    /// The document has an accessibility tree already. It can have one at a time.
    HasTree,
}

impl core::fmt::Display for BuildError {
    fn fmt(&self, f: &mut core::fmt::Formatter<'_>) -> core::fmt::Result {
        f.write_str(match self {
            BuildError::NoRenderTree => "the document has no render tree",
            BuildError::HasPage => "a page shows the document and owns its accessibility tree",
            BuildError::HasTree => "the document has an accessibility tree already",
        })
    }
}

impl core::error::Error for BuildError {}

/// One thing an object can be, besides its role.
#[derive(Clone, Copy, Debug, PartialEq, Eq, Hash)]
#[repr(u32)]
#[non_exhaustive]
pub enum State {
    /// Can be used: not disabled.
    Enabled = sys::MARGEN_AX_STATE_ENABLED,
    /// Reacts to the user. The same as Enabled today; AT-SPI has both.
    Sensitive = sys::MARGEN_AX_STATE_SENSITIVE,
    /// Is not hidden by its style.
    Visible = sys::MARGEN_AX_STATE_VISIBLE,
    /// Is visible and inside the viewport. This comes from layout: in a document without one, which is every document when
    /// this crate runs without the whole engine, it does not say whether the object is on screen.
    Showing = sys::MARGEN_AX_STATE_SHOWING,
    /// Is the current item of its set (aria-current), or the active option of its list.
    Active = sys::MARGEN_AX_STATE_ACTIVE,
    /// Can take the focus.
    Focusable = sys::MARGEN_AX_STATE_FOCUSABLE,
    /// Has the focus, itself or as the active descendant of what has it.
    Focused = sys::MARGEN_AX_STATE_FOCUSED,
    /// Can be checked.
    Checkable = sys::MARGEN_AX_STATE_CHECKABLE,
    /// Its text can be edited.
    Editable = sys::MARGEN_AX_STATE_EDITABLE,
    /// Has a value that cannot be changed.
    ReadOnly = sys::MARGEN_AX_STATE_READ_ONLY,
    /// Is checked.
    Checked = sys::MARGEN_AX_STATE_CHECKED,
    /// Is a toggle button that is pressed.
    Pressed = sys::MARGEN_AX_STATE_PRESSED,
    /// Must be filled in.
    Required = sys::MARGEN_AX_STATE_REQUIRED,
    /// Is a text field of several lines.
    MultiLine = sys::MARGEN_AX_STATE_MULTI_LINE,
    /// Is a text field of one line.
    SingleLine = sys::MARGEN_AX_STATE_SINGLE_LINE,
    /// Its text can be selected with a caret.
    SelectableText = sys::MARGEN_AX_STATE_SELECTABLE_TEXT,
    /// Can be selected.
    Selectable = sys::MARGEN_AX_STATE_SELECTABLE,
    /// Several of its items can be selected.
    Multiselectable = sys::MARGEN_AX_STATE_MULTISELECTABLE,
    /// Is selected.
    Selected = sys::MARGEN_AX_STATE_SELECTED,
    /// Can be expanded and collapsed.
    Expandable = sys::MARGEN_AX_STATE_EXPANDABLE,
    /// Is expanded.
    Expanded = sys::MARGEN_AX_STATE_EXPANDED,
    /// Opens a menu or another popup.
    HasPopup = sys::MARGEN_AX_STATE_HAS_POPUP,
    /// Is laid out horizontally.
    Horizontal = sys::MARGEN_AX_STATE_HORIZONTAL,
    /// Is laid out vertically.
    Vertical = sys::MARGEN_AX_STATE_VERTICAL,
    /// Is neither checked nor unchecked, or has no known value.
    Indeterminate = sys::MARGEN_AX_STATE_INDETERMINATE,
    /// Is a modal dialog.
    Modal = sys::MARGEN_AX_STATE_MODAL,
    /// Is being updated (aria-busy).
    Busy = sys::MARGEN_AX_STATE_BUSY,
    /// Holds a value that is not valid.
    InvalidEntry = sys::MARGEN_AX_STATE_INVALID_ENTRY,
    /// Suggests completions of what is typed.
    SupportsAutocompletion = sys::MARGEN_AX_STATE_SUPPORTS_AUTOCOMPLETION,
}

const ALL_STATES: [State; 29] = [
    State::Enabled,
    State::Sensitive,
    State::Visible,
    State::Showing,
    State::Active,
    State::Focusable,
    State::Focused,
    State::Checkable,
    State::Editable,
    State::ReadOnly,
    State::Checked,
    State::Pressed,
    State::Required,
    State::MultiLine,
    State::SingleLine,
    State::SelectableText,
    State::Selectable,
    State::Multiselectable,
    State::Selected,
    State::Expandable,
    State::Expanded,
    State::HasPopup,
    State::Horizontal,
    State::Vertical,
    State::Indeterminate,
    State::Modal,
    State::Busy,
    State::InvalidEntry,
    State::SupportsAutocompletion,
];

/// The states of an object.
#[derive(Clone, Copy, Default, PartialEq, Eq, Hash)]
pub struct States(u32);

impl States {
    /// Whether the object has this state.
    pub fn contains(self, state: State) -> bool {
        self.0 & state as u32 != 0
    }

    /// The states the object has.
    pub fn iter(self) -> impl Iterator<Item = State> {
        ALL_STATES
            .into_iter()
            .filter(move |state| self.contains(*state))
    }
}

impl core::fmt::Debug for States {
    fn fmt(&self, f: &mut core::fmt::Formatter<'_>) -> core::fmt::Result {
        f.debug_set().entries(self.iter()).finish()
    }
}

/// The value of a slider, a progress bar or another object with a range.
#[derive(Clone, Copy, Debug, PartialEq)]
pub struct Range {
    pub current: f32,
    pub minimum: f32,
    pub maximum: f32,
}

/// A rectangle in CSS pixels, from the top left of the document.
#[derive(Clone, Copy, Debug, PartialEq)]
pub struct Rect {
    pub x: f32,
    pub y: f32,
    pub width: f32,
    pub height: f32,
}

/// The accessibility tree of a [`Document`].
///
/// It describes the document as it was when the tree was built or last [updated](AccessibilityTree::update). A document has
/// one at a time.
pub struct AccessibilityTree {
    raw: NativePtr,
}

// SAFETY: the native tree is only touched on the engine thread; the handle itself is a plain pointer.
unsafe impl Send for AccessibilityTree {}
unsafe impl Sync for AccessibilityTree {}

impl AccessibilityTree {
    /// Builds the accessibility tree of `document`, which must have a render tree.
    pub fn build(document: &Document) -> Result<AccessibilityTree, BuildError> {
        let node = document.node();
        let target = NativePtr::new(node.as_ptr());
        run(move || {
            let mut status: c_int = 0;
            let raw =
                NativePtr::new(unsafe { sys::margen_ax_tree_build(target.get(), &mut status) });
            match status {
                0 => Ok(AccessibilityTree { raw }),
                2 => Err(BuildError::NoRenderTree),
                3 => Err(BuildError::HasPage),
                4 => Err(BuildError::HasTree),
                _ => unreachable!("the node of a document is a document"),
            }
        })
    }

    /// Brings the tree up to date with everything that changed in the document. Update the render tree first: it decides what
    /// is displayed. The object of a node that is still displayed stays the same object, so handles to it stay valid.
    pub fn update(&self) {
        let tree = self.raw;
        run(move || unsafe { sys::margen_ax_tree_update(tree.get()) })
    }

    /// The object of the document itself, above all others. `None` once the document's render tree is gone.
    pub fn root(&self) -> Option<Object> {
        let tree = self.raw;
        run(move || Object::adopt(unsafe { sys::margen_ax_tree_root(tree.get()) }))
    }

    /// The object of a node, or `None` when the tree leaves the node out: it is not displayed, it is hidden from assistive
    /// technology (`aria-hidden`), or it says nothing of its own, as a plain `<div>` does.
    pub fn object(&self, node: &Node) -> Option<Object> {
        let (tree, node) = (self.raw, NativePtr::new(node.as_ptr()));
        run(move || Object::adopt(unsafe { sys::margen_ax_tree_object_of(tree.get(), node.get()) }))
    }

    /// The tree as text: one line for each object, indented by its depth, with its [kind](Object::kind) and name. Meant for
    /// debugging and tests.
    pub fn outline(&self) -> String {
        let mut out = String::new();
        // Walks without recursion, because documents nest deeply.
        let mut stack: Vec<(Object, usize)> =
            self.root().into_iter().map(|root| (root, 0)).collect();
        while let Some((object, depth)) = stack.pop() {
            for _ in 0..depth {
                out.push_str("  ");
            }
            out.push_str(&object.describe());
            out.push('\n');
            stack.extend(
                object
                    .children()
                    .into_iter()
                    .rev()
                    .map(|child| (child, depth + 1)),
            );
        }
        out
    }
}

impl Drop for AccessibilityTree {
    fn drop(&mut self) {
        let tree = self.raw;
        run(move || unsafe { sys::margen_ax_tree_free(tree.get()) });
    }
}

/// One object of an [`AccessibilityTree`]: a button, a heading, a list, a picture.
///
/// This is a handle. The object belongs to the tree and leaves it when its node is removed or hidden; then [`Object::exists`]
/// is false and the other functions answer `None` or empty. The object of an element that was hidden is back when the element
/// is shown again. Two handles are equal when they are of the same object.
pub struct Object {
    raw: NativePtr,
}

// SAFETY: the native handle is only touched on the engine thread; this one is a plain pointer.
unsafe impl Send for Object {}
unsafe impl Sync for Object {}

impl Object {
    fn adopt(raw: *mut sys::margen_ax_object) -> Option<Object> {
        (!raw.is_null()).then(|| Object {
            raw: NativePtr::new(raw),
        })
    }

    /// One of the texts of `margen_ax_text`.
    fn read(&self, which: u32) -> String {
        let object = self.raw;
        run(move || {
            let mut length = 0;
            // SAFETY: the function returns `length` bytes, which are freed once copied.
            unsafe {
                let text: *mut c_char =
                    sys::margen_ax_object_text(object.get(), which, &mut length);
                let copy =
                    String::from_utf8_lossy(core::slice::from_raw_parts(text as *const u8, length))
                        .into_owned();
                sys::margen_ax_string_free(text);
                copy
            }
        })
    }

    /// Whether the object is in the tree now.
    pub fn exists(&self) -> bool {
        let object = self.raw;
        run(move || unsafe { sys::margen_ax_object_exists(object.get()) })
    }

    /// The ARIA role: `"button"`, `"heading"`, `"link"`. Empty for an object that ARIA has no role for.
    pub fn role(&self) -> String {
        self.read(sys::MARGEN_AX_TEXT_ROLE)
    }

    /// The engine's own name of the role, which is finer than ARIA's: `"PopUpButton"`, `"ListMarker"`, `"WebArea"`. Empty only
    /// when the object is gone.
    pub fn kind(&self) -> String {
        self.read(sys::MARGEN_AX_TEXT_KIND)
    }

    /// What the object is called: its label, alternative text or content.
    pub fn name(&self) -> String {
        self.read(sys::MARGEN_AX_TEXT_NAME)
    }

    /// What is said about the object besides its name, such as its `title`. Empty when there is nothing.
    pub fn description(&self) -> String {
        self.read(sys::MARGEN_AX_TEXT_DESCRIPTION)
    }

    /// The value as text: what a field holds, the chosen option of a menu, the marker of a list item. The
    /// marker's text comes from layout and is empty without one.
    pub fn value(&self) -> String {
        self.read(sys::MARGEN_AX_TEXT_VALUE)
    }

    /// The text the object shows: what a paragraph, a table cell or a field says, with that of everything inside it. A run of
    /// text is not an object of its own; it belongs to the object it is in.
    pub fn text(&self) -> String {
        self.read(sys::MARGEN_AX_TEXT_TEXT)
    }

    /// The value of a slider or a progress bar, with its limits. `None` for an object without a range.
    pub fn range(&self) -> Option<Range> {
        let object = self.raw;
        run(move || {
            let mut range = Range {
                current: 0.0,
                minimum: 0.0,
                maximum: 0.0,
            };
            unsafe {
                sys::margen_ax_object_range(
                    object.get(),
                    &mut range.current,
                    &mut range.minimum,
                    &mut range.maximum,
                )
            }
            .then_some(range)
        })
    }

    /// The states the object has.
    pub fn states(&self) -> States {
        let object = self.raw;
        States(run(move || unsafe {
            sys::margen_ax_object_states(object.get())
        }))
    }

    /// The level of a heading, from 1. `None` when the object is not a heading.
    pub fn heading_level(&self) -> Option<u32> {
        let object = self.raw;
        let level = run(move || unsafe { sys::margen_ax_object_heading_level(object.get()) });
        (level > 0).then_some(level)
    }

    /// Where the object is, with any text that sticks out of its box. `None` while the document has no layout,
    /// which is always when this crate runs without the whole engine.
    pub fn bounds(&self) -> Option<Rect> {
        let object = self.raw;
        run(move || {
            let mut rect = [0.0f32; 4];
            let [x, y, width, height] =
                unsafe { sys::margen_ax_object_bounds(object.get(), rect.as_mut_ptr()) }
                    .then_some(rect)?;
            Some(Rect {
                x,
                y,
                width,
                height,
            })
        })
    }

    /// The node the object stands for. `None` for an object without one, such as the marker of a list item.
    pub fn node(&self) -> Option<Node> {
        let object = self.raw;
        let node = run(move || NativePtr::new(unsafe { sys::margen_ax_object_node(object.get()) }));
        // SAFETY: the native side hands over one reference to the node.
        (!node.is_null()).then(|| unsafe { Node::from_raw(node.get()) })
    }

    /// The object this one is a child of. `None` for the root.
    pub fn parent(&self) -> Option<Object> {
        let object = self.raw;
        run(move || Object::adopt(unsafe { sys::margen_ax_object_parent(object.get()) }))
    }

    /// The children, in reading order.
    pub fn children(&self) -> Vec<Object> {
        let object = self.raw;
        run(move || {
            let mut count = 0;
            // SAFETY: a non-null array holds `count` handles, which the objects take over.
            unsafe {
                let array = sys::margen_ax_object_children(object.get(), &mut count);
                if array.is_null() {
                    return Vec::new();
                }
                let children = core::slice::from_raw_parts(array, count)
                    .iter()
                    .filter_map(|raw| Object::adopt(*raw))
                    .collect();
                sys::margen_ax_object_array_free(array);
                children
            }
        })
    }

    /// One line of [`AccessibilityTree::outline`].
    fn describe(&self) -> String {
        if !self.exists() {
            return String::from("(gone)");
        }
        let (kind, name) = (self.kind(), self.name());
        if name.is_empty() {
            kind
        } else {
            alloc::format!("{kind} {name:?}")
        }
    }
}

impl PartialEq for Object {
    fn eq(&self, other: &Object) -> bool {
        let (a, b) = (self.raw, other.raw);
        run(move || unsafe { sys::margen_ax_object_same(a.get(), b.get()) })
    }
}

impl core::fmt::Debug for Object {
    fn fmt(&self, f: &mut core::fmt::Formatter<'_>) -> core::fmt::Result {
        write!(f, "Object({})", self.describe())
    }
}

impl Drop for Object {
    fn drop(&mut self) {
        let object = self.raw;
        run(move || unsafe { sys::margen_ax_object_free(object.get()) });
    }
}

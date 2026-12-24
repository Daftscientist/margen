/* SPDX-License-Identifier: MIT OR Apache-2.0 */
/* Copyright (c) 2026 Margen contributors */

MARGEN_API margen_event_listener* margen_event_listener_new(margen_event_listener_handle_event_fn handle_event, void* user_data, margen_free_fn free_user_data);

/* Element.DOMString? getAttribute(DOMString qualifiedName);
 */
MARGEN_API margen_status margen_element_get_attribute(margen_element* self, margen_str qualified_name, margen_string* result);

/* Element.attribute DOMString id; (getter)
 */
MARGEN_API margen_string margen_element_id(margen_element* self);

/* Element.attribute DOMString id; (setter)
 */
MARGEN_API margen_status margen_element_set_id(margen_element* self, margen_str value);

/* Element.attribute DOMTokenList classList; (getter)
 */
MARGEN_API margen_dom_token_list* margen_element_class_list(margen_element* self);

/* DOMTokenList.undefined add(DOMString... tokens);
 */
MARGEN_API margen_status margen_dom_token_list_add(margen_dom_token_list* self, margen_str_slice tokens);

/* DOMTokenList.boolean contains(DOMString token);
 */
MARGEN_API margen_status margen_dom_token_list_contains(margen_dom_token_list* self, margen_str token, bool* result);

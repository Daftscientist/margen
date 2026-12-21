//! A cached image in this crate alone. resload keeps an image's bytes, its load and its clients; the drawable image the
//! bytes become comes from an image layer above it, which this test program does not link. So the image must load,
//! account for and keep its bytes and report the state of its load, while having no image and an empty size, as an
//! image whose data has not given a size yet. It must not report a decoding error for bytes nothing could decode.
//! One test, in its own test binary, because the memory cache is one per process.

use resload::{memory_cache, CachedResource, Client, ImageClient, Request, Response};

// A complete 1x1 PNG. Nothing here decodes it; a decoder would find it valid.
const PNG: &[u8] = &[
    0x89, 0x50, 0x4e, 0x47, 0x0d, 0x0a, 0x1a, 0x0a, 0x00, 0x00, 0x00, 0x0d, 0x49, 0x48, 0x44, 0x52, 0x00, 0x00, 0x00, 0x01,
    0x00, 0x00, 0x00, 0x01, 0x08, 0x06, 0x00, 0x00, 0x00, 0x1f, 0x15, 0xc4, 0x89, 0x00, 0x00, 0x00, 0x0d, 0x49, 0x44, 0x41,
    0x54, 0x78, 0x9c, 0x63, 0xf8, 0xcf, 0xc0, 0xf0, 0x1f, 0x00, 0x05, 0x00, 0x01, 0xff, 0x89, 0x99, 0x3d, 0x1d, 0x00, 0x00,
    0x00, 0x00, 0x49, 0x45, 0x4e, 0x44, 0xae, 0x42, 0x60, 0x82,
];

fn png_response(url: &str, length: usize) -> Response {
    let mut response = Response::new(url, "image/png", Some(length as u64), None);
    response.set_status(200, "OK");
    response.set_header("Cache-Control", "max-age=3600");
    response
}

#[test]
fn image_without_an_image_layer() {
    memory_cache::set_capacities(0, 1 << 20, 1 << 22);
    let url = "https://images.test/pixel.png";

    // Pending: the load has started, and there is no image yet.
    let image = CachedResource::new_image(&Request::new(url), "https://images.test");
    let client = ImageClient::new();
    assert!(image.attach_image_client(&client));
    assert_eq!(image.client_count(), 1);
    assert!(!image.is_loaded());
    assert!(!image.error_occurred());
    assert!(!image.has_image_content());
    assert!(!image.has_drawable_image(), "without an image layer there is nothing to draw, not even the empty image");
    assert_eq!(image.image_size_at_zoom(1.0), Some((0.0, 0.0)));
    assert_eq!(image.natural_image_size(1.0), Some((0.0, 0.0)));
    assert_eq!(client.image_changed_count(), 0);
    assert_eq!(client.finished_count(), 0);

    // Its bytes arrive and the load finishes: the resource is loaded and holds them; the image is still absent.
    image.finish(&png_response(url, PNG.len()), PNG);
    assert!(image.is_loaded());
    assert!(!image.error_occurred(), "bytes that were not decoded are not a decoding error");
    assert!(!image.will_paint_broken_image());
    assert_eq!(image.url(), url);
    assert_eq!(image.mime_type(), "image/png");
    assert_eq!(image.status_text(), "OK");
    assert_eq!(image.body().as_deref(), Some(PNG));
    assert_eq!(image.encoded_size(), PNG.len() as u64);
    assert!(image.cache_size() > PNG.len() as u64, "the cache also counts the object and its response");
    assert!(!image.has_image_content());
    assert!(!image.has_drawable_image());
    // No size at any zoom or density: an empty size stays empty (only a non-empty side is kept at one pixel or more).
    for factor in [1.0, 0.5, 2.0] {
        assert_eq!(image.image_size_at_zoom(factor), Some((0.0, 0.0)));
        assert_eq!(image.natural_image_size(factor), Some((0.0, 0.0)));
    }
    // The client heard the end of the load, once as an image change and once as the finished load.
    assert_eq!(client.image_changed_count(), 1);
    assert_eq!(client.finished_count(), 1);

    // A client added afterwards hears that the load finished; there is still no image to tell it about.
    let late = ImageClient::new();
    assert!(image.attach_image_client(&late));
    assert_eq!(late.finished_count(), 1);
    assert_eq!(late.image_changed_count(), 0);
    assert!(!image.has_image_content());
    assert_eq!(image.client_count(), 2);

    // The memory cache holds it like any resource: live while a client uses it, evicted once dead.
    assert!(memory_cache::add(&image));
    assert_eq!(memory_cache::lookup(&Request::new(url)), Some(image.id()));
    memory_cache::prune_dead_to(0);
    assert!(image.in_cache());
    assert!(image.detach_image_client(&client));
    assert!(image.detach_image_client(&late));
    assert_eq!(image.client_count(), 0);
    memory_cache::prune_dead_to(0);
    assert!(!image.in_cache());
    assert_eq!(memory_cache::lookup(&Request::new(url)), None);
    // Evicted, it still holds its bytes for whoever has it.
    assert_eq!(image.body().as_deref(), Some(PNG));

    // Image questions about a resource that is not an image have no answer.
    let raw = CachedResource::new(&Request::new("https://images.test/data.json"), "https://images.test");
    assert_eq!(raw.image_size_at_zoom(1.0), None);
    assert_eq!(raw.natural_image_size(1.0), None);
    assert!(!raw.has_image_content());
    assert!(!raw.attach_image_client(&client));
    assert_eq!(raw.client_count(), 0);
    let raw_client = Client::new();
    raw.attach(&raw_client);
    assert_eq!(raw.client_count(), 1);
    raw.detach(&raw_client);
}

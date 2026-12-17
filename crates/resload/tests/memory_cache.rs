//! The memory cache is one per process, so its whole insert, lookup and evict cycle is one test, in its own test
//! binary. Every step calls the engine's own C++ through the crate's C shim.

use resload::{memory_cache, CachedResource, Client, Request, Response};

fn loaded_resource(url: &str, document_origin: &str, body: &[u8], client: Option<&Client>) -> CachedResource {
    let resource = CachedResource::new(&Request::new(url), document_origin);
    if let Some(client) = client {
        resource.attach(client);
    }
    let mut response = Response::new(url, "application/json", Some(body.len() as u64), Some("utf-8"));
    response.set_status(200, "OK");
    response.set_header("Cache-Control", "max-age=3600");
    resource.finish(&response, body);
    resource
}

#[test]
fn memory_cache_insert_lookup_evict() {
    memory_cache::set_capacities(0, 1 << 20, 1 << 22);
    assert_eq!(memory_cache::size(), 0);

    // A resource a page uses: its client hears the body and the end of the load.
    let client = Client::new();
    let body = vec![b'a'; 1000];
    let live = loaded_resource("https://cache.test/live.json", "https://cache.test", &body, Some(&client));
    assert_eq!(client.bytes_received(), 1000);
    assert_eq!(client.finished_count(), 1);
    assert_eq!(live.client_count(), 1);
    assert!(live.is_loaded());
    assert!(!live.error_occurred());
    assert!(!live.is_expired());
    assert_eq!(live.url(), "https://cache.test/live.json");
    assert_eq!(live.mime_type(), "application/json");
    assert_eq!(live.status_text(), "OK");
    assert_eq!(live.body().as_deref(), Some(body.as_slice()));
    assert_eq!(live.encoded_size(), 1000);
    assert!(live.cache_size() > 1000, "the cache also counts the object and its response");
    assert!(live.is_cors_same_origin());
    assert!(!live.is_cross_origin());

    // Insert and look up: by URL without the fragment, not by any other URL.
    assert!(!live.in_cache());
    assert!(memory_cache::add(&live));
    assert!(live.in_cache());
    assert_eq!(memory_cache::lookup(&Request::new("https://cache.test/live.json")), Some(live.id()));
    assert_eq!(memory_cache::lookup(&Request::new("https://cache.test/live.json#section")), Some(live.id()));
    assert_eq!(memory_cache::lookup(&Request::new("https://cache.test/other.json")), None);
    assert_eq!(memory_cache::size(), live.cache_size());

    // Only GET loads are cached.
    let mut post = Request::new("https://cache.test/post");
    post.set_method("POST");
    let posted = CachedResource::new(&post, "https://cache.test");
    assert!(!memory_cache::add(&posted));
    assert_eq!(memory_cache::lookup(&post), None);

    // A resource no page uses is dead: pruning evicts it and keeps the live one.
    let dead = loaded_resource("https://other.test/dead.json", "https://cache.test", &[b'b'; 2000], None);
    assert!(dead.is_cross_origin());
    assert!(memory_cache::add(&dead));
    assert_eq!(memory_cache::lookup(&Request::new("https://other.test/dead.json")), Some(dead.id()));
    assert_eq!(memory_cache::size(), live.cache_size() + dead.cache_size());
    memory_cache::prune_dead_to(0);
    assert!(!dead.in_cache());
    assert_eq!(memory_cache::lookup(&Request::new("https://other.test/dead.json")), None);
    assert!(live.in_cache());
    assert_eq!(memory_cache::size(), live.cache_size());
    // The evicted resource still holds its data for whoever has it.
    assert_eq!(dead.encoded_size(), 2000);

    // Once its client goes, the live resource is dead too.
    live.detach(&client);
    assert_eq!(live.client_count(), 0);
    memory_cache::prune_dead_to(0);
    assert!(!live.in_cache());
    assert_eq!(memory_cache::lookup(&Request::new("https://cache.test/live.json")), None);
    assert_eq!(memory_cache::size(), 0);

    // Removing and evicting everything.
    let removed = loaded_resource("https://cache.test/removed.json", "https://cache.test", b"{}", None);
    assert!(memory_cache::add(&removed));
    memory_cache::remove(&removed);
    assert!(!removed.in_cache());
    assert_eq!(memory_cache::lookup(&Request::new("https://cache.test/removed.json")), None);
    let evicted = loaded_resource("https://cache.test/evicted.json", "https://cache.test", b"{}", None);
    let kept_live = loaded_resource("https://cache.test/kept.json", "https://cache.test", b"{}", Some(&client));
    assert!(memory_cache::add(&evicted));
    assert!(memory_cache::add(&kept_live));
    memory_cache::evict_all();
    assert!(!evicted.in_cache());
    assert!(!kept_live.in_cache(), "evicting everything takes live resources too");
    assert_eq!(memory_cache::size(), 0);
    kept_live.detach(&client);

    // Capacity: dead resources beyond the dead capacity go, least recently used first.
    let resources: Vec<CachedResource> = (0..4)
        .map(|index| loaded_resource(&format!("https://cache.test/lru-{index}.json"), "https://cache.test", &[b'c'; 1000], None))
        .collect();
    for resource in &resources {
        assert!(memory_cache::add(resource));
    }
    let each = resources[0].cache_size();
    assert_eq!(memory_cache::size(), 4 * each);
    // Room for two and a half: pruning cuts to 95% of that, so the two least recently used go.
    let capacity = (each * 5 / 2) as u32;
    memory_cache::set_capacities(0, capacity, 4 * capacity);
    memory_cache::prune_dead();
    let cached: Vec<bool> = resources.iter().map(CachedResource::in_cache).collect();
    assert_eq!(cached, [false, false, true, true]);
    assert_eq!(memory_cache::lookup(&Request::new("https://cache.test/lru-0.json")), None);
    assert_eq!(memory_cache::lookup(&Request::new("https://cache.test/lru-3.json")), Some(resources[3].id()));
    assert_eq!(memory_cache::size(), 2 * each);
}

//! Digests and Subresource Integrity matching. Every test calls the engine's own C++ through the crate's C shim: the
//! digests come from margen-wtf's built-in SHA-2 (PAL's `CryptoDigest`), and the matching is WebKit's
//! `matchIntegrityMetadata` over a cached resource.

use resload::{digest, CachedResource, HashAlgorithm, Request, Response};

fn hex(bytes: &[u8]) -> String {
    bytes.iter().map(|byte| format!("{byte:02x}")).collect()
}

#[test]
fn digests_match_the_fips_180_examples() {
    // The examples of FIPS 180-4 (NIST's "Examples with Intermediate Values"), plus the empty message.
    let abc = b"abc";
    let two_blocks_256 = b"abcdbcdecdefdefgefghfghighijhijkijkljklmklmnlmnomnopnopq";
    let two_blocks_512 = b"abcdefghbcdefghicdefghijdefghijkefghijklfghijklmghijklmnhijklmnoijklmnopjklmnopqklmnopqrlmnopqrsmnopqrstnopqrstu";

    assert_eq!(hex(&digest(HashAlgorithm::Sha256, abc)), "ba7816bf8f01cfea414140de5dae2223b00361a396177a9cb410ff61f20015ad");
    assert_eq!(hex(&digest(HashAlgorithm::Sha256, b"")), "e3b0c44298fc1c149afbf4c8996fb92427ae41e4649b934ca495991b7852b855");
    assert_eq!(hex(&digest(HashAlgorithm::Sha256, two_blocks_256)), "248d6a61d20638b8e5c026930c3e6039a33ce45964ff2167f6ecedd419db06c1");

    assert_eq!(
        hex(&digest(HashAlgorithm::Sha384, abc)),
        "cb00753f45a35e8bb5a03d699ac65007272c32ab0eded1631a8b605a43ff5bed8086072ba1e7cc2358baeca134c825a7"
    );
    assert_eq!(
        hex(&digest(HashAlgorithm::Sha384, b"")),
        "38b060a751ac96384cd9327eb1b1e36a21fdb71114be07434c0cc7bf63f6e1da274edebfe76f65fbd51ad2f14898b95b"
    );
    assert_eq!(
        hex(&digest(HashAlgorithm::Sha384, two_blocks_512)),
        "09330c33f71147e83d192fc782cd1b4753111b173b3b05d22fa08086e3b0f712fcc7c71a557e2db966c3e9fa91746039"
    );

    assert_eq!(
        hex(&digest(HashAlgorithm::Sha512, abc)),
        "ddaf35a193617abacc417349ae20413112e6fa4e89a97ea20a9eeee64b55d39a2192992a274fc1a836ba3c23a3feebbd454d4423643ce80e2a9ac94fa54ca49f"
    );
    assert_eq!(
        hex(&digest(HashAlgorithm::Sha512, b"")),
        "cf83e1357eefb8bdf1542850d66d8007d620e4050b5715dc83f4a921d36ce9ce47d0d13c5d85f2b0ff8318d2877eec2f63b931bd47417a81a538327af927da3e"
    );
    assert_eq!(
        hex(&digest(HashAlgorithm::Sha512, two_blocks_512)),
        "8e959b75dae313da8cf4f72814fc143f8f7779c6eb9f7fa17299aeadb6889018501d289e4900f7e4331b99dec4b5433ac7d329eeb6dd26545e96e55b874be909"
    );
}

#[test]
fn long_messages_span_many_blocks() {
    // FIPS 180-4's long example: one million times "a" (15625 SHA-256 blocks).
    let million = vec![b'a'; 1_000_000];
    assert_eq!(hex(&digest(HashAlgorithm::Sha256, &million)), "cdc76e5c9914fb9281a1c7e284d73e67f1809a48a497200e046d39ccc7112cd0");
}

fn loaded_resource(url: &str, document_origin: &str, body: &[u8]) -> CachedResource {
    let resource = CachedResource::new(&Request::new(url), document_origin);
    let mut response = Response::new(url, "application/json", Some(body.len() as u64), Some("utf-8"));
    response.set_status(200, "OK");
    resource.finish(&response, body);
    resource
}

#[test]
fn integrity_metadata_is_checked_against_the_body() {
    // The digests of this body, base64: sha256, sha384 and sha512.
    let body = br#"{"ok":true}"#;
    let sha256 = "sha256-QGLtr3UPuAdOfoPgyQKMlOMkaKi28WFHdDKO8EUVD5M=";
    let sha384 = "sha384-yGhx10fbZzIv+BOnf2LIo93Vqsam5FSEV8f61vZlLK/brQEOS4JrUa4RS3MQLybE";
    let sha512 = "sha512-GA6jz256AMsS7P984JW4zvGSFiHeaBpk5eU+PvwM9gU+VXIF8r25udWvTePVTHnRybHEdLg4l1kMZHsektnJOg==";
    let wrong384 = "sha384-AAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAA";

    // Only a response that may be read (same origin, or CORS) is eligible for integrity checks. Which responses are
    // opaque is decided by the loader, above this crate; a resource filled here is always readable.
    let resource = loaded_resource("https://example.com/data.json", "https://example.com", body);
    assert!(resource.is_cors_same_origin());
    for metadata in [sha256, sha384, sha512] {
        assert!(resource.matches_integrity(metadata), "{metadata}");
    }
    assert!(!resource.matches_integrity(wrong384));
    // Only the strongest hash function in the list counts: a matching sha256 does not save a wrong sha384.
    assert!(!resource.matches_integrity(&format!("{sha256} {wrong384}")));
    // Among hashes of the strongest function, one match is enough.
    assert!(resource.matches_integrity(&format!("{wrong384} {sha384}")));
    // Metadata with no hash the engine knows matches anything.
    assert!(resource.matches_integrity(""));
    assert!(resource.matches_integrity("md5-AAAA"));
}

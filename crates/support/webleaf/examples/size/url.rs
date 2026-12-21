// Size probe (see compare/size.sh): the smallest program that uses the whole `url` feature.
fn main() {
    let input = std::env::args().nth(1).unwrap();
    let mut url = webleaf::url::Url::parse(&input, None).unwrap();
    url.set_host("example.org");
    println!("{} {}", url.href(), webleaf::url::domain_to_ascii(url.host()));
}

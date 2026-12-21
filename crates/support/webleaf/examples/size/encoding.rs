// Size probe (see compare/size.sh): the smallest program that uses the whole `encoding` feature.
use std::io::Read;
fn main() {
    let mut input = Vec::new();
    std::io::stdin().read_to_end(&mut input).unwrap();
    let encoding =
        webleaf::encoding::Encoding::for_label(std::env::args().nth(1).as_deref().unwrap_or("utf-8")).unwrap();
    let text = encoding.decode(&input).text.into_owned();
    let (bytes, _) = encoding.encode(&text);
    println!("{}", bytes.len());
}

// Size probe (see compare/size.sh): the same program with no library, to subtract what the probes share.
fn main() {
    println!("{:?}", std::env::args().nth(1));
}

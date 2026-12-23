// Temporary, never committed: runs every example and every language suite against libmargen on the remote builder.
#[test]
fn every_language() {
    let script = r#"set -ux
cd /src
cargo build --release -p margen
mkdir -p /tmp/bun
curl -fsSL -o /tmp/bun/bun.zip https://github.com/oven-sh/bun/releases/download/bun-v1.1.38/bun-linux-x64.zip
python3 -c 'import zipfile;zipfile.ZipFile("/tmp/bun/bun.zip").extractall("/tmp/bun")'
chmod +x /tmp/bun/bun-linux-x64/bun
export PATH=/tmp/bun/bun-linux-x64:$PATH
export TMPDIR=/src/tmp-verify; mkdir -p $TMPDIR
rc=0
sh examples/run.sh target/release/libmargen.so /tmp/reports || rc=1
python3 examples/check-docs.py /tmp/reports docs/EXAMPLES.md examples/README.md || rc=1
sh bindings/conformance/run-engine.sh /src/target/release/libmargen.so /tmp/conformance > /tmp/engine.log 2>&1 || rc=1
tail -5 /tmp/engine.log
grep -E '^==|done$|FAILED|skipped|not ok|rror' /tmp/engine.log
exit $rc"#;
    let status = std::process::Command::new("bash").arg("-c").arg(script).stdout(std::io::stderr()).status().unwrap();
    assert!(status.success());
}

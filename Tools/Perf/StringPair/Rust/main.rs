// The Rust arm of the String pair bench (Tools/Perf/StringPair/run.mjs): the
// same cells as Jet/run.jet, written as idiomatic owned-String Rust.
use std::ffi::CString;
use std::os::raw::c_char;

extern "C" {
    fn strlen(s: *const c_char) -> usize;
}

fn short() -> usize {
    let mut kept: Vec<String> = Vec::new();
    for i in 0..2_000_000usize {
        kept.push(format!("k{}-{}", i % 1000, i));
    }
    kept.iter().map(|text| text.len()).sum()
}

fn append_snapshots() -> usize {
    let mut s = String::new();
    let mut snapshots: Vec<String> = Vec::new();
    for i in 0..2_000_000usize {
        s.push_str("abcdefgh");
        if i % 50000 == 0 {
            snapshots.push(s.clone());
        }
    }
    s.len() + snapshots.iter().map(|snapshot| snapshot.len()).sum::<usize>()
}

fn prepend() -> usize {
    let mut s = String::from("x");
    for _ in 0..200000 {
        s.insert_str(0, "ab");
    }
    s.len()
}

fn document(lines: usize, tail: &str) -> String {
    let mut text = String::new();
    for i in 0..lines {
        text.push_str(&format!("key{} = value number {}{} ; rest of the line\n", i, i, tail));
    }
    text
}

fn parse_keep(tail: &str) -> usize {
    let text = document(1000000, tail);
    let mut fields: Vec<String> = Vec::new();
    for line in text.lines() {
        let after = line.split_once('=').map(|(_, rest)| rest).unwrap_or("");
        let before = after.split_once(';').map(|(head, _)| head).unwrap_or(after);
        fields.push(before.trim().to_string());
    }
    fields.iter().map(|field| field.len()).sum()
}

fn unicode() -> usize {
    let mut text = String::new();
    for _ in 0..50000 {
        text.push_str("héllo wörld ünïcode ");
    }
    let mut total = 0;
    for _ in 0..200 {
        total += text.chars().count();
    }
    total
}

fn c_call() -> usize {
    let names: Vec<String> = (0..1000).map(|i| format!("a C argument of thirty bytes {}", i % 10)).collect();
    let mut total = 0;
    for i in 0..20_000_000usize {
        let arg = CString::new(names[i % 1000].as_str()).expect("no NUL");
        total += unsafe { strlen(arg.as_ptr()) };
    }
    total
}

fn main() {
    let cell = std::env::args().nth(1).unwrap_or_default();
    let result: i64 = match cell.as_str() {
        "short" => short() as i64,
        "append_snapshots" => append_snapshots() as i64,
        "prepend" => prepend() as i64,
        "parse_keep_short" => parse_keep("") as i64,
        "parse_keep_long" => parse_keep(" with a longer tail") as i64,
        "unicode" => unicode() as i64,
        "c_call" => c_call() as i64,
        _ => -1,
    };
    println!("{}", result);
}

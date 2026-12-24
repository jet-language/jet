// A recursive-descent JSON reader into a tree: the Rust standard library has none.
use std::{env, fs};

enum Value {
    Null,
    Bool(bool),
    Int(i64),
    Float(#[allow(dead_code)] f64),
    Text(String),
    Array(Vec<Value>),
    Object(Vec<(String, Value)>),
}

struct Reader<'a> {
    source: &'a str,
    bytes: &'a [u8],
    at: usize,
}

impl Reader<'_> {
    fn peek(&self) -> u8 {
        self.bytes.get(self.at).copied().unwrap_or(0)
    }

    fn space(&mut self) {
        while matches!(self.peek(), b' ' | b'\n' | b'\r' | b'\t') {
            self.at += 1;
        }
    }

    fn take(&mut self, byte: u8) -> Option<()> {
        (self.peek() == byte).then(|| self.at += 1)
    }

    fn word(&mut self, word: &str, value: Value) -> Option<Value> {
        self.bytes[self.at..].starts_with(word.as_bytes()).then(|| {
            self.at += word.len();
            value
        })
    }

    fn hex4(&mut self) -> Option<u32> {
        let digits = self.bytes.get(self.at..self.at + 4)?;
        self.at += 4;
        digits.iter().try_fold(0, |value, digit| Some(value * 16 + (*digit as char).to_digit(16)?))
    }

    fn text(&mut self) -> Option<String> {
        self.take(b'"')?;
        let mut out = String::new();
        loop {
            let from = self.at;
            while self.peek() >= 0x20 && self.peek() != b'"' && self.peek() != b'\\' {
                self.at += 1;
            }
            out.push_str(&self.source[from..self.at]);
            if self.take(b'"').is_some() {
                return Some(out);
            }
            self.take(b'\\')?;
            let escape = self.peek();
            self.at += 1;
            out.push(match escape {
                b'"' | b'\\' | b'/' => escape as char,
                b'b' => '\u{8}',
                b'f' => '\u{c}',
                b'n' => '\n',
                b'r' => '\r',
                b't' => '\t',
                b'u' => {
                    let mut point = self.hex4()?;
                    if (0xD800..0xDC00).contains(&point) {
                        self.take(b'\\')?;
                        self.take(b'u')?;
                        let low = self.hex4()?;
                        if !(0xDC00..0xE000).contains(&low) {
                            return None;
                        }
                        point = 0x10000 + ((point - 0xD800) << 10) + (low - 0xDC00);
                    }
                    char::from_u32(point)?
                }
                _ => return None,
            });
        }
    }

    fn digits(&mut self) -> Option<()> {
        let from = self.at;
        while self.peek().is_ascii_digit() {
            self.at += 1;
        }
        (self.at > from).then_some(())
    }

    fn number(&mut self) -> Option<Value> {
        let from = self.at;
        let mut whole = true;
        let _ = self.take(b'-');
        if self.take(b'0').is_none() {
            self.digits()?;
        }
        if self.take(b'.').is_some() {
            whole = false;
            self.digits()?;
        }
        if matches!(self.peek(), b'e' | b'E') {
            whole = false;
            self.at += 1;
            if matches!(self.peek(), b'+' | b'-') {
                self.at += 1;
            }
            self.digits()?;
        }
        let spelled = &self.source[from..self.at];
        Some(if whole { Value::Int(spelled.parse().ok()?) } else { Value::Float(spelled.parse().ok()?) })
    }

    fn value(&mut self, depth: usize) -> Option<Value> {
        if depth > 256 {
            return None;
        }
        self.space();
        match self.peek() {
            b'"' => Some(Value::Text(self.text()?)),
            b't' => self.word("true", Value::Bool(true)),
            b'f' => self.word("false", Value::Bool(false)),
            b'n' => self.word("null", Value::Null),
            b'[' => {
                self.at += 1;
                let mut items = Vec::new();
                self.space();
                if self.take(b']').is_some() {
                    return Some(Value::Array(items));
                }
                loop {
                    items.push(self.value(depth + 1)?);
                    self.space();
                    if self.take(b']').is_some() {
                        return Some(Value::Array(items));
                    }
                    self.take(b',')?;
                }
            }
            b'{' => {
                self.at += 1;
                let mut entries: Vec<(String, Value)> = Vec::new();
                self.space();
                if self.take(b'}').is_some() {
                    return Some(Value::Object(entries));
                }
                loop {
                    self.space();
                    let key = self.text()?;
                    if entries.iter().any(|(name, _)| *name == key) {
                        return None;
                    }
                    self.space();
                    self.take(b':')?;
                    let value = self.value(depth + 1)?;
                    entries.push((key, value));
                    self.space();
                    if self.take(b'}').is_some() {
                        return Some(Value::Object(entries));
                    }
                    self.take(b',')?;
                }
            }
            _ => self.number(),
        }
    }
}

fn parse(source: &str) -> Option<Value> {
    let mut reader = Reader { source, bytes: source.as_bytes(), at: 0 };
    let value = reader.value(0)?;
    reader.space();
    (reader.at == source.len()).then_some(value)
}

fn main() {
    let path = env::args().nth(1).expect("missing input");
    let source = fs::read_to_string(path).expect("can't read the input");
    let (mut records, mut score, mut passed, mut city_bytes) = (0, 0, 0, 0);
    for round in 1..=20 {
        let Some(Value::Array(items)) = parse(&source) else { panic!("not a JSON array") };
        records += items.len();
        if round < 20 {
            continue;
        }
        for item in &items {
            let Value::Object(entries) = item else { panic!("not a record") };
            for (name, value) in entries {
                match (name.as_str(), value) {
                    ("score", Value::Int(points)) => score += points,
                    ("ok", Value::Bool(true)) => passed += 1,
                    ("city", Value::Text(city)) => city_bytes += city.len(),
                    _ => {}
                }
            }
        }
    }
    println!("records {records} score {score} passed {passed} city_bytes {city_bytes}");
}

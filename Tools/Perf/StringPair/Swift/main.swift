// The Swift arm of the String pair bench (Tools/Perf/StringPair/run.mjs): the
// same cells as Jet/run.jet, written with Swift's String.
#if canImport(Glibc)
import Glibc
#endif

func shortCell() -> Int {
    var kept: [String] = []
    for i in 0..<2_000_000 { kept.append("k\(i % 1000)-\(i)") }
    var total = 0
    for text in kept { total += text.utf8.count }
    return total
}

func appendSnapshots() -> Int {
    var s = ""
    var snapshots: [String] = []
    for i in 0..<2_000_000 {
        s += "abcdefgh"
        if i % 50000 == 0 { snapshots.append(s) }
    }
    var total = s.utf8.count
    for snapshot in snapshots { total += snapshot.utf8.count }
    return total
}

func prepend() -> Int {
    var s = "x"
    for _ in 0..<200000 { s.insert(contentsOf: "ab", at: s.startIndex) }
    return s.utf8.count
}

func document(_ lines: Int, _ tail: String) -> String {
    var text = ""
    for i in 0..<lines { text += "key\(i) = value number \(i)\(tail) ; rest of the line\n" }
    return text
}

func trim(_ text: Substring) -> Substring {
    var start = text.startIndex
    var end = text.endIndex
    while start < end && (text[start] == " " || text[start] == "\t") { start = text.index(after: start) }
    while end > start && (text[text.index(before: end)] == " " || text[text.index(before: end)] == "\t") { end = text.index(before: end) }
    return text[start..<end]
}

func parseKeep(_ tail: String) -> Int {
    let text = document(1000000, tail)
    var fields: [String] = []
    for line in text.split(separator: "\n", omittingEmptySubsequences: false) {
        let after = line.firstIndex(of: "=").map { line[line.index(after: $0)...] } ?? ""
        let before = after.firstIndex(of: ";").map { after[..<$0] } ?? after
        fields.append(String(trim(before)))
    }
    var total = 0
    for field in fields { total += field.utf8.count }
    return total
}

func unicode() -> Int {
    var text = ""
    for _ in 0..<50000 { text += "héllo wörld ünïcode " }
    var total = 0
    for _ in 0..<200 { total += text.unicodeScalars.count }
    return total
}

func cCall() -> Int {
    var names: [String] = []
    for i in 0..<1000 { names.append("a C argument of thirty bytes \(i % 10)") }
    var total = 0
    for i in 0..<20_000_000 { total += Int(strlen(names[i % 1000])) }
    return total
}

let cell = CommandLine.arguments.count > 1 ? CommandLine.arguments[1] : ""
var result = -1
switch cell {
case "short": result = shortCell()
case "append_snapshots": result = appendSnapshots()
case "prepend": result = prepend()
case "parse_keep_short": result = parseKeep("")
case "parse_keep_long": result = parseKeep(" with a longer tail")
case "unicode": result = unicode()
case "c_call": result = cCall()
default: result = -1
}
print(result)

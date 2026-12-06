// The C++ arm of the String pair bench (Tools/Perf/StringPair/run.mjs): the
// same cells as Jet/run.jet, written with std::string.
#include <cstdio>
#include <cstring>
#include <string>
#include <string_view>
#include <vector>

static long short_cell() {
    std::vector<std::string> kept;
    for (long i = 0; i < 2000000; i++) {
        kept.push_back("k" + std::to_string(i % 1000) + "-" + std::to_string(i));
    }
    long total = 0;
    for (const auto &text : kept) total += (long)text.size();
    return total;
}

static long append_snapshots() {
    std::string s;
    std::vector<std::string> snapshots;
    for (long i = 0; i < 2000000; i++) {
        s += "abcdefgh";
        if (i % 50000 == 0) snapshots.push_back(s);
    }
    long total = (long)s.size();
    for (const auto &snapshot : snapshots) total += (long)snapshot.size();
    return total;
}

static long prepend() {
    std::string s = "x";
    for (long i = 0; i < 200000; i++) s.insert(0, "ab");
    return (long)s.size();
}

static std::string document(long lines, const std::string &tail) {
    std::string text;
    for (long i = 0; i < lines; i++) {
        text += "key" + std::to_string(i) + " = value number " + std::to_string(i) + tail + " ; rest of the line\n";
    }
    return text;
}

static std::string_view trim(std::string_view text) {
    size_t start = 0;
    while (start < text.size() && (text[start] == ' ' || text[start] == '\t')) start++;
    size_t end = text.size();
    while (end > start && (text[end - 1] == ' ' || text[end - 1] == '\t')) end--;
    return text.substr(start, end - start);
}

static long parse_keep(const std::string &tail) {
    std::string text = document(1000000, tail);
    std::vector<std::string> fields;
    std::string_view rest(text);
    while (!rest.empty()) {
        size_t newline = rest.find('\n');
        std::string_view line = rest.substr(0, newline);
        rest = newline == std::string_view::npos ? std::string_view() : rest.substr(newline + 1);
        size_t eq = line.find('=');
        std::string_view after = eq == std::string_view::npos ? std::string_view() : line.substr(eq + 1);
        size_t semi = after.find(';');
        std::string_view before = semi == std::string_view::npos ? after : after.substr(0, semi);
        fields.emplace_back(trim(before));
    }
    long total = 0;
    for (const auto &field : fields) total += (long)field.size();
    return total;
}

static long count_scalars(const std::string &text) {
    long count = 0;
    for (unsigned char byte : text) count += (byte & 0xC0) != 0x80;
    return count;
}

static long unicode() {
    std::string text;
    for (long i = 0; i < 50000; i++) text += "héllo wörld ünïcode ";
    long total = 0;
    for (long i = 0; i < 200; i++) total += count_scalars(text);
    return total;
}

static long c_call() {
    std::vector<std::string> names;
    for (long i = 0; i < 1000; i++) names.push_back("a C argument of thirty bytes " + std::to_string(i % 10));
    long total = 0;
    for (long i = 0; i < 20000000; i++) total += (long)strlen(names[i % 1000].c_str());
    return total;
}

int main(int argc, char **argv) {
    std::string cell = argc > 1 ? argv[1] : "";
    long result = -1;
    if (cell == "short") result = short_cell();
    else if (cell == "append_snapshots") result = append_snapshots();
    else if (cell == "prepend") result = prepend();
    else if (cell == "parse_keep_short") result = parse_keep("");
    else if (cell == "parse_keep_long") result = parse_keep(" with a longer tail");
    else if (cell == "unicode") result = unicode();
    else if (cell == "c_call") result = c_call();
    std::printf("%ld\n", result);
    return 0;
}

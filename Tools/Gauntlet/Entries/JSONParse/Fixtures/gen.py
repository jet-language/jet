import json
import sys


RECORDS = 26_000


def main(out_path):
    records = [
        {
            "id": index,
            "name": f"record {index}",
            "city": ["Zürich", "New York", "東京", 'Say "hi"\n'][index % 4],
            "score": index * 7919 % 100_003,
            "ratio": index / 8,
            "ok": index % 3 == 0,
        }
        for index in range(RECORDS)
    ]
    with open(out_path, "w", encoding="utf-8", newline="\n") as output:
        json.dump(records, output, ensure_ascii=False, separators=(",", ":"))


if __name__ == "__main__":
    if len(sys.argv) != 2:
        raise SystemExit("usage: gen.py OUTPUT")
    main(sys.argv[1])

import json
import sys


def main(path):
    with open(path, encoding="utf-8") as source:
        text = source.read()
    records = 0
    for _ in range(20):
        tree = json.loads(text)
        records += len(tree)
    score = sum(item["score"] for item in tree)
    passed = sum(1 for item in tree if item["ok"])
    city_bytes = sum(len(item["city"].encode()) for item in tree)
    print(f"records {records} score {score} passed {passed} city_bytes {city_bytes}")


if __name__ == "__main__":
    main(sys.argv[1])

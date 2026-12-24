import os


def main() -> None:
    count = int(input())
    os.mkdir("small-files.d")
    for i in range(count):
        with open(f"small-files.d/{i}", "wb") as out:
            out.write(b"record %d\n" % i)
    total = 0
    for i in range(count):
        path = f"small-files.d/{i}"
        with open(path, "rb") as text:
            total += len(text.read())
        os.unlink(path)
    os.rmdir("small-files.d")
    print(f"{count} files, {total} bytes")


if __name__ == "__main__":
    main()

import os


def main() -> None:
    count = int(input())
    os.mkdir("renames.d")
    for i in range(count):
        open(f"renames.d/new-{i}", "wb").close()
    for i in range(count):
        os.rename(f"renames.d/new-{i}", f"renames.d/done-{i}")
    renamed = sum(entry.name.startswith("done-") for entry in os.scandir("renames.d"))
    for i in range(count):
        os.unlink(f"renames.d/done-{i}")
    os.rmdir("renames.d")
    print(f"{renamed} renamed")


if __name__ == "__main__":
    main()

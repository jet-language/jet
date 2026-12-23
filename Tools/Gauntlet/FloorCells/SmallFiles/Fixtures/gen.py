import sys


def main() -> None:
    with open(sys.argv[1], "w", encoding="ascii", newline="\n") as out:
        out.write("10000\n")


if __name__ == "__main__":
    main()

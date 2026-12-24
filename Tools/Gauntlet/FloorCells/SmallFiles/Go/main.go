package main

import (
	"fmt"
	"os"
)

func check(err error) {
	if err != nil {
		panic(err)
	}
}

func main() {
	var count, total int
	_, err := fmt.Scan(&count)
	check(err)
	check(os.Mkdir("small-files.d", 0o755))
	for i := 0; i < count; i++ {
		check(os.WriteFile(fmt.Sprintf("small-files.d/%d", i), []byte(fmt.Sprintf("record %d\n", i)), 0o644))
	}
	for i := 0; i < count; i++ {
		path := fmt.Sprintf("small-files.d/%d", i)
		text, err := os.ReadFile(path)
		check(err)
		total += len(text)
		check(os.Remove(path))
	}
	check(os.Remove("small-files.d"))
	fmt.Printf("%d files, %d bytes\n", count, total)
}

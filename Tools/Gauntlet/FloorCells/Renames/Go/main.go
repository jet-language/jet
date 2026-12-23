package main

import (
	"fmt"
	"os"
	"strings"
)

func check(err error) {
	if err != nil {
		panic(err)
	}
}

func main() {
	var count int
	_, err := fmt.Scan(&count)
	check(err)
	check(os.Mkdir("renames.d", 0o755))
	for i := 0; i < count; i++ {
		file, err := os.Create(fmt.Sprintf("renames.d/new-%d", i))
		check(err)
		check(file.Close())
	}
	for i := 0; i < count; i++ {
		check(os.Rename(fmt.Sprintf("renames.d/new-%d", i), fmt.Sprintf("renames.d/done-%d", i)))
	}
	entries, err := os.ReadDir("renames.d")
	check(err)
	renamed := 0
	for _, entry := range entries {
		if strings.HasPrefix(entry.Name(), "done-") {
			renamed++
		}
	}
	for i := 0; i < count; i++ {
		check(os.Remove(fmt.Sprintf("renames.d/done-%d", i)))
	}
	check(os.Remove("renames.d"))
	fmt.Printf("%d renamed\n", renamed)
}

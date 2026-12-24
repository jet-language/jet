package main

import (
	"encoding/json"
	"fmt"
	"os"
)

func main() {
	text, err := os.ReadFile(os.Args[1])
	if err != nil {
		panic(err)
	}
	records := 0
	var tree []any
	for round := 0; round < 20; round++ {
		var value any
		if err := json.Unmarshal(text, &value); err != nil {
			panic(err)
		}
		tree = value.([]any)
		records += len(tree)
	}
	score, passed, cityBytes := 0, 0, 0
	for _, item := range tree {
		record := item.(map[string]any)
		score += int(record["score"].(float64))
		if record["ok"].(bool) {
			passed++
		}
		cityBytes += len(record["city"].(string))
	}
	fmt.Printf("records %d score %d passed %d city_bytes %d\n", records, score, passed, cityBytes)
}

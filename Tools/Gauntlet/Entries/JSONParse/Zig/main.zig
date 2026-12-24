const std = @import("std");

pub fn main(init: std.process.Init) !void {
    const arena = init.arena.allocator();
    const args = try init.minimal.args.toSlice(arena);
    const text = try std.Io.Dir.cwd().readFileAlloc(init.io, args[1], arena, .limited(16 * 1024 * 1024));
    var records: usize = 0;
    var score: i64 = 0;
    var passed: usize = 0;
    var city_bytes: usize = 0;
    var round: usize = 1;
    while (round <= 20) : (round += 1) {
        const tree = try std.json.parseFromSlice(std.json.Value, std.heap.smp_allocator, text, .{});
        defer tree.deinit();
        const items = tree.value.array.items;
        records += items.len;
        if (round < 20) continue;
        for (items) |item| {
            const record = item.object;
            score += record.get("score").?.integer;
            if (record.get("ok").?.bool) passed += 1;
            city_bytes += record.get("city").?.string.len;
        }
    }
    var output_buffer: [128]u8 = undefined;
    var stdout = std.Io.File.Writer.init(.stdout(), init.io, &output_buffer);
    try stdout.interface.print("records {} score {} passed {} city_bytes {}\n", .{ records, score, passed, city_bytes });
    try stdout.interface.flush();
}

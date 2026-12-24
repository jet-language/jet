const std = @import("std");

pub fn main(init: std.process.Init) !void {
    const io = init.io;
    var in_buf: [64]u8 = undefined;
    var reader = std.Io.File.Reader.init(.stdin(), io, &in_buf);
    const line = try reader.interface.takeDelimiter('\n') orelse return error.NoCount;
    const count = try std.fmt.parseInt(usize, line, 10);
    const cwd = std.Io.Dir.cwd();
    try cwd.createDir(io, "small-files.d", .default_dir);
    var path_buf: [64]u8 = undefined;
    var text_buf: [64]u8 = undefined;
    for (0..count) |i| {
        const path = try std.fmt.bufPrint(&path_buf, "small-files.d/{d}", .{i});
        const text = try std.fmt.bufPrint(&text_buf, "record {d}\n", .{i});
        try cwd.writeFile(io, .{ .sub_path = path, .data = text });
    }
    var total: usize = 0;
    for (0..count) |i| {
        const path = try std.fmt.bufPrint(&path_buf, "small-files.d/{d}", .{i});
        total += (try cwd.readFile(io, path, &text_buf)).len;
        try cwd.deleteFile(io, path);
    }
    try cwd.deleteDir(io, "small-files.d");
    var out_buf: [64]u8 = undefined;
    var writer = std.Io.File.Writer.init(.stdout(), io, &out_buf);
    try writer.interface.print("{d} files, {d} bytes\n", .{ count, total });
    try writer.interface.flush();
}

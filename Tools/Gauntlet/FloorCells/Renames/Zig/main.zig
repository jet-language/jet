const std = @import("std");

pub fn main(init: std.process.Init) !void {
    const io = init.io;
    var in_buf: [64]u8 = undefined;
    var reader = std.Io.File.Reader.init(.stdin(), io, &in_buf);
    const line = try reader.interface.takeDelimiter('\n') orelse return error.NoCount;
    const count = try std.fmt.parseInt(usize, line, 10);
    const cwd = std.Io.Dir.cwd();
    try cwd.createDir(io, "renames.d", .default_dir);
    var from_buf: [64]u8 = undefined;
    var to_buf: [64]u8 = undefined;
    for (0..count) |i| {
        const from = try std.fmt.bufPrint(&from_buf, "renames.d/new-{d}", .{i});
        (try cwd.createFile(io, from, .{})).close(io);
    }
    for (0..count) |i| {
        const from = try std.fmt.bufPrint(&from_buf, "renames.d/new-{d}", .{i});
        const to = try std.fmt.bufPrint(&to_buf, "renames.d/done-{d}", .{i});
        try cwd.rename(from, cwd, to, io);
    }
    var renamed: usize = 0;
    var dir = try cwd.openDir(io, "renames.d", .{ .iterate = true });
    var entries = dir.iterate();
    while (try entries.next(io)) |entry| renamed += @intFromBool(std.mem.startsWith(u8, entry.name, "done-"));
    dir.close(io);
    for (0..count) |i| {
        try cwd.deleteFile(io, try std.fmt.bufPrint(&to_buf, "renames.d/done-{d}", .{i}));
    }
    try cwd.deleteDir(io, "renames.d");
    var out_buf: [64]u8 = undefined;
    var writer = std.Io.File.Writer.init(.stdout(), io, &out_buf);
    try writer.interface.print("{d} renamed\n", .{renamed});
    try writer.interface.flush();
}

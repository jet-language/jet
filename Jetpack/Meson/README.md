# Build a Meson target from Jet

Add this directory as a path dependency named `meson`. Install Meson, Ninja
and a POSIX shell on the build host. A build function can attach the result
to a Jet target.

```jet
use meson

build: fn(b: Build) -[Exec, FS]> Err! {
    #Impure("configure and compile the project") {
        step: meson.compile(b, "x86_64-linux", "project", "build-dir",
            ["project/input.txt"], "result.txt", ["cp"])!
        app: b.add_executable("app", ["main.jet"], [step])!
        b.default(app)
    }
}
```

Use the host target triple. Supply each input relative to the package root
and the output relative to the build directory. The package declares
`meson.build` itself. The final argument lists additional programs Meson
needs on its search path. Each program is a build probe. The normal action
sandbox and the caller's `Exec` and `FS` grants apply. Only the named output
is published. See the complete project in
`Tests/Cases/BuildEntry/MesonProvider.fixture`.

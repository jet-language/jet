# Jet for Neovim

Neovim includes an LSP client, so Jet needs only a configuration for it. The
recipe needs Neovim 0.12 or later: it starts the server through a `cmd`
function that receives the resolved configuration, which 0.11 does not pass.
This folder holds that configuration in Neovim's runtime layout:

- [`lsp/jet.lua`](lsp/jet.lua) is the server configuration that
  `vim.lsp.enable('jet')` reads. It starts `jet self lsp` for `jet` buffers
  in the project root: the nearest folder that holds `workspace.jet`,
  `package.jet` or `.git`.
- [`ftdetect/jet.lua`](ftdetect/jet.lua) gives `.jet` files the `jet`
  filetype, which Neovim does not know on its own.

## Install

Put this folder on `'runtimepath'` and enable the server, in `init.lua`:

```lua
vim.opt.runtimepath:prepend('/path/to/jet/Tools/Editors/Neovim')
vim.lsp.enable('jet')
```

With a plugin manager, add the folder as a local plugin instead (for
lazy.nvim, `{ dir = '/path/to/jet/Tools/Editors/Neovim' }`) and keep the
`vim.lsp.enable('jet')` line.

Open a `.jet` file and `:checkhealth vim.lsp` lists the `jet` client. The
server's diagnostics, completion, hover, navigation, rename, formatting,
quick-fixes, semantic tokens and inlay hints arrive through Neovim's built-in
LSP maps: `K` for hover, `CTRL-]` for definition, `grn` for rename and `gra`
for code actions.

## Server discovery

The server is `jet` on `PATH`, as in the VS Code and Zed extensions. Pin
another executable by overriding the command after the recipe loads:

```lua
vim.lsp.config('jet', { cmd = { '/path/to/jet', 'self', 'lsp' } })
```

A command list replaces the recipe's own, which also drops the recipe's
project-root working folder; the server then runs in Neovim's working folder.

Whichever `jet` starts, a project that selects another jet (a realized `jet:`
pin, or a Jet toolchain tree whose compiler build wrote its own jet) is served
by that jet; `jet self toolchain` in the project names it on its `binary:`
line.

## Checks

The editor client matrix runs this recipe headless against the real server,
next to the VS Code extension in VSCodium and the Zed extension:

```sh
jet test Compiler --profile cases --filter editor_client_matrix
```

[`Tests/matrix.lua`](Tests/matrix.lua) is the script the Neovim case gives the
editor. Each case needs its editor on `PATH` (`nix develop .#full` provides
all three) and reports SKIP-HOST without it.

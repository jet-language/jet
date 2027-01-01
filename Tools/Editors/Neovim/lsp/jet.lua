-- The Jet language server for Neovim 0.12 and later. `vim.lsp.enable('jet')`
-- reads this file from 'runtimepath' by its name (see ../README.md).
--
-- The server is `jet self lsp`, with `jet` found on PATH, as the VS Code and
-- Zed extensions start it. It runs in the project root, the nearest folder
-- holding a root marker, so a project that selects its own toolchain is
-- served by that toolchain; a loose file outside any project starts it in
-- Neovim's working folder.
---@type vim.lsp.Config
return {
  cmd = function(dispatchers, config)
    return vim.lsp.rpc.start({ 'jet', 'self', 'lsp' }, dispatchers, {
      cwd = config.cmd_cwd or config.root_dir,
      env = config.cmd_env,
      detached = config.detached,
    })
  end,
  filetypes = { 'jet' },
  root_markers = { 'workspace.jet', 'package.jet', '.git' },
}

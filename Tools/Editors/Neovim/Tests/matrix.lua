-- The Neovim leg of the editor client matrix
-- (Tests/Cases/LSP/editor_client_matrix_neovim.case). The case starts Neovim
-- headless with this folder's recipe on 'runtimepath' and
-- `vim.lsp.enable('jet')`, as ../README.md tells a user to, then runs this
-- script. It reads the matrix spec named by $JET_MATRIX_SPEC, whose paths are
-- relative to the spec's folder, drives the language server through Neovim's
-- own client and writes one row per check to the spec's `result` file. Each
-- row reads what the user would see: the diagnostics Neovim shows, the hover
-- window it opens, and where the cursor lands after go-to-definition.
local spec_path = os.getenv('JET_MATRIX_SPEC')
local spec = vim.json.decode(table.concat(vim.fn.readfile(spec_path), '\n'))
local spec_dir = vim.fs.dirname(vim.fs.abspath(spec_path))
local file = vim.fs.joinpath(spec_dir, spec.file)
local result_path = vim.fs.joinpath(spec_dir, spec.result)
local version = vim.version()
local result = {
  editor = 'Neovim',
  version = string.format('%d.%d.%d', version.major, version.minor, version.patch),
  rows = {},
}

local function row(name, passed, detail)
  table.insert(result.rows, { row = name, status = passed and 'pass' or 'fail', detail = detail })
  return passed
end

local function wait(condition)
  return vim.wait(spec.timeout_ms, condition, 50)
end

local function shown(buf)
  local out = {}
  for _, d in ipairs(vim.diagnostic.get(buf)) do
    table.insert(out, string.format('%d:%d %s %s', d.lnum + 1, d.col + 1, tostring(d.code), d.message))
  end
  return out
end

local function floating_text()
  for _, win in ipairs(vim.api.nvim_list_wins()) do
    if vim.api.nvim_win_get_config(win).relative ~= '' then
      local lines = vim.api.nvim_buf_get_lines(vim.api.nvim_win_get_buf(win), 0, -1, false)
      return table.concat(lines, '\n'), win
    end
  end
  return nil
end

local function matrix()
  vim.cmd.edit(vim.fn.fnameescape(file))
  local buf = vim.api.nvim_get_current_buf()
  if vim.bo[buf].filetype ~= 'jet' then
    row('diagnostics', false, 'the recipe did not set filetype jet (got "' .. vim.bo[buf].filetype .. '")')
    return
  end
  local client
  if not wait(function()
    client = vim.lsp.get_clients({ bufnr = buf, name = 'jet' })[1]
    return client ~= nil and client.initialized
  end) then
    row('diagnostics', false, 'no jet client attached and initialized within ' .. spec.timeout_ms .. ' ms')
    return
  end

  local want = spec.diagnostic
  local seen = wait(function()
    for _, d in ipairs(vim.diagnostic.get(buf)) do
      if d.code == want.code and d.lnum == want.line and d.col == want.character then
        return true
      end
    end
    return false
  end)
  local listed = table.concat(shown(buf), '; ')
  row('diagnostics', seen, seen and listed or ('expected ' .. want.code .. ' at ' .. (want.line + 1) .. ':' .. (want.character + 1) .. ', shown: [' .. listed .. ']'))

  local lines = vim.split(spec.edited, '\n', { plain = true })
  if lines[#lines] == '' then
    table.remove(lines)
  end
  vim.api.nvim_buf_set_lines(buf, 0, -1, false, lines)
  local fresh = wait(function()
    return #vim.diagnostic.get(buf) == 0
  end)
  row('fresh-verdict', fresh, fresh and 'no diagnostics after the edit' or ('still shown after the edit: [' .. table.concat(shown(buf), '; ') .. ']'))

  vim.api.nvim_win_set_cursor(0, { spec.hover.line + 1, spec.hover.character })
  vim.lsp.buf.hover()
  local text, float
  local opened = wait(function()
    text, float = floating_text()
    return text ~= nil and text ~= ''
  end)
  local holds = opened and text:find(spec.hover.contains, 1, true) ~= nil
  row('hover', holds, opened and ('hover window: ' .. text:gsub('\n', ' | ')) or 'no hover window opened')
  if float then
    vim.api.nvim_win_close(float, true)
  end

  vim.api.nvim_win_set_cursor(0, { spec.definition.line + 1, spec.definition.character })
  vim.lsp.buf.definition()
  local target = spec.definition.target_line + 1
  local landed = wait(function()
    local cursor = vim.api.nvim_win_get_cursor(0)
    return vim.api.nvim_get_current_buf() == buf and cursor[1] == target and cursor[2] == spec.definition.target_character
  end)
  local cursor = vim.api.nvim_win_get_cursor(0)
  row('definition', landed, string.format('cursor at %d:%d, expected %d:%d', cursor[1], cursor[2] + 1, target, spec.definition.target_character + 1))

  -- Neovim's own shutdown: the `shutdown` request, then `exit`.
  client:stop()
  wait(function()
    return client:is_stopped()
  end)
end

local ok, err = pcall(matrix)
if not ok then
  row('script', false, 'the matrix script failed: ' .. tostring(err))
end
vim.fn.writefile({ vim.json.encode(result) }, result_path)
vim.cmd('qall!')

# TechC Neovim Plugin

Neovim support for TechC with LSP integration, syntax highlighting, and keybindings.

## Installation

### Using lazy.nvim

```lua
{
  'techc-lang/techc.nvim',
  config = function()
    require('techc').setup({
      lsp_path = '/usr/local/bin/techc-lsp.py',  -- Path to LSP server
      on_attach = function(client, bufnr)
        -- Your LSP on_attach config
      end,
      capabilities = require('cmp_nvim_lsp').default_capabilities(),
    })
  end,
}
```

### Using packer.nvim

```lua
use {
  'techc-lang/techc.nvim',
  config = function()
    require('techc').setup()
  end
}
```

### Manual Installation

1. Copy `techc.lua` to `~/.config/nvim/lua/techc.lua`
2. Copy `techc-lsp.py` to `/usr/local/bin/` and make it executable
3. Add to your `init.lua`:

```lua
require('techc').setup({
  lsp_path = '/usr/local/bin/techc-lsp.py',
})
```

## Features

- **Syntax Highlighting**: C-based syntax with TechC keywords
- **LSP Support**: Code completion, diagnostics, and hover
- **Keybindings**:
  - `<leader>tb` - Build project
  - `<leader>td` - Start dev server
  - `<leader>tc` - Compile current file

## Requirements

- Neovim >= 0.8
- nvim-lspconfig
- Python 3 (for LSP server)
- TechC compiler installed

## Configuration

```lua
require('techc').setup({
  -- Path to LSP server (default: 'techc-lsp.py')
  lsp_path = '/usr/local/bin/techc-lsp.py',
  
  -- LSP on_attach callback
  on_attach = function(client, bufnr)
    -- Your custom LSP keybindings
    vim.keymap.set('n', 'gd', vim.lsp.buf.definition, { buffer = bufnr })
    vim.keymap.set('n', 'K', vim.lsp.buf.hover, { buffer = bufnr })
  end,
  
  -- LSP capabilities
  capabilities = require('cmp_nvim_lsp').default_capabilities(),
})
```

## Syntax Highlighting

The plugin provides syntax highlighting for:
- C code (base syntax)
- `template`, `script`, and `signal` keywords
- Template event bindings like `on:click={increment}`
- `import` statements
- CSS imports
- Component imports

## LSP Features

- **Code Completion**: Auto-complete for TechC functions, imports, and blocks
- **Diagnostics**: Real-time error checking
- **Hover**: Documentation on hover
- **Go to Definition**: Jump to component definitions

## Troubleshooting

### LSP not starting

Check if the LSP server is executable:
```bash
chmod +x /usr/local/bin/techc-lsp.py
```

Check LSP logs:
```vim
:LspLog
```

### Syntax highlighting not working

Ensure filetype is detected:
```vim
:set filetype?
```

Should show `filetype=techc`

## License

MIT

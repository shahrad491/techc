-- TechC Neovim Plugin
-- Add this to your Neovim config to enable TechC support

local M = {}

-- Setup function
function M.setup(opts)
  opts = opts or {}
  
  -- Set filetype for .techc files
  vim.filetype.add({
    extension = {
      techc = 'techc',
    },
  })
  
  -- Configure LSP
  local lspconfig = require('lspconfig')
  local configs = require('lspconfig.configs')
  
  -- Register TechC LSP if not already registered
  if not configs.techc then
    configs.techc = {
      default_config = {
        cmd = { opts.lsp_path or 'techc-lsp.py' },
        filetypes = { 'techc' },
        root_dir = function(fname)
          return lspconfig.util.find_git_ancestor(fname) or vim.fn.getcwd()
        end,
        settings = {},
      },
    }
  end
  
  -- Start LSP for .techc files
  lspconfig.techc.setup({
    on_attach = opts.on_attach,
    capabilities = opts.capabilities,
  })
  
  -- Syntax highlighting
  vim.api.nvim_create_autocmd('FileType', {
    pattern = 'techc',
    callback = function()
      -- Set basic options
      vim.bo.commentstring = '// %s'
      vim.bo.comments = 'sO:* -,mO:*  ,exO:*/,s1:/*,mb:*,ex:*/,://'
      
      -- Enable C syntax as base
      vim.cmd('runtime! syntax/c.vim')
      
      -- Add TechC-specific syntax
      vim.cmd([[
        syntax keyword techcKeyword template script import from signal
        syntax match techcImport /import\s\+\w\+\s\+from\s\+"[^"]*"/
        syntax match techcCSSImport /import\s\+"[^"]*\.css"/
        syntax match techcEventBinding /on:[A-Za-z_][A-Za-z0-9_-]*={[A-Za-z_][A-Za-z0-9_]*}/
        
        highlight link techcKeyword Keyword
        highlight link techcImport Include
        highlight link techcCSSImport Include
        highlight link techcEventBinding Function
      ]])
    end,
  })
  
  -- Keymaps for .techc files
  vim.api.nvim_create_autocmd('FileType', {
    pattern = 'techc',
    callback = function(args)
      local bufnr = args.buf
      
      -- Build command
      vim.keymap.set('n', '<leader>txb', function()
        vim.cmd('!techc build')
      end, { buffer = bufnr, desc = 'TechC: Build project' })
      
      -- Dev server
      vim.keymap.set('n', '<leader>txd', function()
        vim.cmd('!techc dev')
      end, { buffer = bufnr, desc = 'TechC: Start dev server' })
      
      -- Compile current file
      vim.keymap.set('n', '<leader>txc', function()
        local file = vim.fn.expand('%')
        vim.cmd('!techc compile ' .. file)
      end, { buffer = bufnr, desc = 'TechC: Compile current file' })
    end,
  })
end

return M

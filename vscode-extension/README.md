# TechC Language Support for VSCode

Official VSCode extension for TechC - the C-first WebAssembly framework.

## Features

- **Syntax Highlighting**: Full syntax support for .techc files
- **IntelliSense**: Code completion for TechC functions and keywords
- **Diagnostics**: Real-time error checking
- **Commands**: Build, dev server, and compile commands
- **LSP Integration**: Full Language Server Protocol support

## Installation

### From VSIX

1. Download the latest `.vsix` file from releases
2. Open VSCode
3. Go to Extensions (Ctrl+Shift+X)
4. Click "..." menu → "Install from VSIX"
5. Select the downloaded file

### From Source

```bash
cd vscode-extension
npm install
npm run compile
vsce package
code --install-extension techc-*.vsix
```

## Requirements

- TechC compiler installed (`techc` command available)
- Python 3 (for LSP server)
- TechC LSP server (`techc-lsp.py`)

## Configuration

Open VSCode settings and configure:

```json
{
  "techc.compilerPath": "techc",
  "techc.lspPath": "/usr/local/bin/techc-lsp.py"
}
```

## Commands

- **TechC: Build Project** - Build the current project
- **TechC: Start Dev Server** - Start development server
- **TechC: Compile Current File** - Compile the active file

Access via Command Palette (Ctrl+Shift+P) or right-click menu.

## Keyboard Shortcuts

You can add custom shortcuts in `keybindings.json`:

```json
[
  {
    "key": "ctrl+shift+b",
    "command": "techc.build",
    "when": "editorLangId == techc"
  },
  {
    "key": "ctrl+shift+d",
    "command": "techc.dev",
    "when": "editorLangId == techc"
  }
]
```

## Syntax Highlighting

The extension provides syntax highlighting for:
- C code (base)
- `import` statements
- `template {}` blocks (HTML)
- `script {}` blocks (JavaScript)
- TechC-specific keywords

## IntelliSense

Auto-completion for:
- TechC functions (`printf`, `print`, `println`, `set_text`, `set_text_int`, etc.)
- Template event bindings like `on:click={increment}`
- Import statements
- Template and script blocks
- C standard library functions

## Troubleshooting

### Extension not activating

Check the Output panel (View → Output) and select "TechC" from the dropdown.

### LSP not working

1. Verify LSP server is installed:
   ```bash
   which techc-lsp.py
   ```

2. Check LSP server is executable:
   ```bash
   chmod +x /usr/local/bin/techc-lsp.py
   ```

3. Check extension settings for correct path

### Syntax highlighting not working

1. Ensure file has `.techc` extension
2. Check language mode in bottom-right corner
3. Reload window (Ctrl+Shift+P → "Reload Window")

## Development

```bash
cd vscode-extension
npm install
npm run watch
```

Press F5 to launch Extension Development Host.

## Contributing

Contributions welcome! Please submit issues and PRs to the main TechC repository.

## License

MIT

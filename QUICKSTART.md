# TechC Quick Start Guide

## Installation

```bash
./install.sh
```

## Create Your First App

```bash
techc init my-first-app
cd my-first-app
techc dev
```

Open http://localhost:4500 - you'll see a working counter!

## File Structure

```
my-first-app/
├── main.techc      # Entry point - imports App component
├── src/
│   └── app.techc   # Counter component with C logic
├── main.css        # Global styles
└── .env            # Dev server config
```

## Understanding the Code

### main.techc (Entry Point)
```techc
import "./main.css"
import App from "./src/app.techc"

template {
  <div class="counter-container">
    <App />
  </div>
}
```

### src/app.techc (Component)
```techc
#include "techc.h"

void update_count();

int count = 0;

void increment(void) {
  count++;
  update_count();
}

void update_count(void) {
  set_text_int("count", count);
}

template {
  <div>
    <h1>Count: <span id="count">0</span></h1>
    <button on:click={increment}>Increment</button>
  </div>
}
```

TechC generates the JavaScript event glue for `on:click={increment}`. C updates the DOM explicitly through helpers from `techc.h`, such as `set_text()` and `set_text_int()`.

## Key Concepts

### 1. Everything is C by Default
No need for `[C]...[/C]` blocks. Just write C code:

```techc
#include "techc.h"

int myVar = 42;

void myFunction() {
  printf("Hello!");
}
```

### 2. Special Blocks

Only two special blocks:

```techc
template {
  <!-- HTML here -->
}

script {
  // JavaScript here
}
```

### 3. Imports

Import CSS:
```techc
import "./styles.css"
```

Import components:
```techc
import MyComponent from "./components/my-component.techc"
```

Use in template:
```techc
template {
  <MyComponent />
}
```

## Commands

```bash
techc init <name>      # Create new project
techc init <name> --yes # Create project without prompts
techc build            # Build for production
techc dev              # Start dev server
techc doctor           # Check local toolchain
techc compile <file>   # Compile single file
```

## Examples

More examples live in `examples/`, including counter, todo, component import, and nested components.

## Editor Setup

### Neovim

Add to your config:
```lua
require('techc').setup({
  lsp_path = '/usr/local/bin/techc-lsp.py',
})
```

### VSCode

Install the TechC extension from `vscode-extension/` folder.

## Common Patterns

### State Management
```techc
#include "techc.h"

typedef struct {
  int count;
  char name[256];
} State;

State state = {0, "User"};

void updateState() {
  printf("%d,%s", state.count, state.name);
}
```

### Multiple Components
```techc
// main.techc
import Header from "./header.techc"
import Footer from "./footer.techc"
import Content from "./content.techc"

template {
  <div id="app">
    <Header />
    <Content />
    <Footer />
  </div>
}
```

### Styling
```techc
// Import global styles
import "./global.css"
import "./theme.css"

// Component-specific styles in CSS file
```

## Tips

1. **Use `#include "techc.h"`** for printf and other I/O functions
2. **Forward declare functions** if they're used before definition
3. **Keep C logic in components** - JavaScript is just for DOM bridge
4. **Use dev server** for fast iteration with auto-refresh
5. **Check LSP errors** in your editor for instant feedback

## Troubleshooting

### Build fails
- Ensure clang is installed with wasm32 target
- Check that techc.h is in the project directory or installed

### Dev server doesn't refresh
- Check browser console for errors
- Ensure port 4500 is not in use (or change in .env)

### LSP not working
- Verify `techc-lsp.py` is executable
- Check editor LSP logs

## Next Steps

1. Modify the counter example
2. Add more components
3. Build something cool!
4. Share your project

## Resources

- README.md - Full documentation
- CHANGELOG.md - What's new
- SUMMARY.md - Technical details
- Examples in the repo

Happy coding with TechC! 🚀

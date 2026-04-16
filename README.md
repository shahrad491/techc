# TechC Compiler

A C-first framework that compiles to WebAssembly. Write your logic in C, define templates, and let TechC handle the rest.

## Philosophy

TechC is designed with C at its core. Everything not explicitly marked as `template {}` or `script {}` is treated as C code. This approach provides:

- **Performance**: C code compiled to WebAssembly runs fast
- **Type safety**: Leverage C's type system
- **Simplicity**: No complex build configurations
- **Modularity**: Import components and compose your app

## Features

- C-first: Everything is C by default
- Modular component system with imports
- WebAssembly compilation
- Template resolution (components)
- Script block merging
- CSS imports with path aliases
- Dev server with auto-refresh
- Production builds

## Installation

```bash
./install.sh
```

Or manually:
```bash
make
sudo cp techc /usr/local/bin/
sudo mkdir -p /usr/local/share/techc
sudo cp src/techc.h /usr/local/share/techc/
```

## Quick Start

```bash
techc init my-app
cd my-app
techc dev
```

Open http://localhost:4500 in your browser.

## TechC Syntax

### Everything is C by default

```techc
// src/counter.techc
#include "techc.h"

signal int count = 0;

void increment(void) {
  count++;
  set_text_int("count", count);
}

void decrement(void) {
  count--;
  set_text_int("count", count);
}

template {
  <div class="counter">
    <h1>Count: <span id="count">0</span></h1>
    <button on:click={increment}>+</button>
    <button on:click={decrement}>-</button>
  </div>
}
```

The compiler turns `on:click={increment}` into generated JavaScript that calls the exported WASM function. Use `set_text()` and `set_text_int()` from `techc.h` for explicit DOM updates. `script {}` is still available as an escape hatch, but the starter app no longer needs manual button wiring.

### Imports

Import CSS files:
```techc
import "./styles.css"
import "./theme.css"
```

Import components:
```techc
import Counter from "./src/counter.techc"
import Header from "./src/header.techc"
```

Use imported components in templates:
```techc
template {
  <div id="app">
    <Header />
    <Counter />
  </div>
}
```

### Path Aliases

Use `./` for relative paths from the current file:
```techc
import "./main.css"           // Same directory
import "./src/app.techc"      // Subdirectory
```

### Template Blocks

Define HTML structure:
```techc
template {
  <div class="my-component">
    <h1>Hello TechC!</h1>
    <p>This is a template</p>
  </div>
}
```

### Script Blocks

JavaScript for DOM manipulation and WASM bridge:
```techc
script {
  console.log('Component loaded');
  
  // Your JavaScript here
}
```

Scripts from imported components are automatically merged.

## Commands

### `techc init <name>`

Create a new TechC project with:
- `main.techc` - Entry point
- `src/app.techc` - Main component with counter example
- `main.css` - Global styles
- `info.json` - Project metadata
- `.env` - Dev server configuration

Use `techc init <name> --yes` for noninteractive defaults.

### `techc build`

Build for production. Creates `build/` folder with:
- `index.html` - Compiled output
- Static assets from `public/`

### `techc dev`

Start development server:
- Watches project files for changes
- Auto-rebuilds on save
- Auto-refreshes browser
- Runs on port 4500 (configurable in `.env`)

### `techc doctor`

Check the local TechC toolchain:
- clang availability
- wasm32 target support
- `techc.h` availability
- project markers when run inside an app

### `techc compile <file>`

Compile a single `.techc` file:
```bash
techc compile app.techc -o output.html
```

## Project Structure

```
my-app/
├── src/
│   └── app.techc          # Main component
├── public/
│   ├── index.html         # HTML shell with TechC placeholders
│   └── robots.txt         # Copied to build/
├── main.techc             # Entry point
├── main.css               # Global styles
├── techc.h                # Project-local WASM runtime header
├── info.json              # Project metadata
├── .env                   # Dev server config
└── .gitignore
```

## The techc.h Header

The `#include "techc.h"` provides:

- `printf(fmt, ...)` - Print formatted output
- `print(str)` - Print string
- `println(str)` - Print string with newline
- `print_int(n)` - Print integer
- `print_float(f, decimals)` - Print float
- `set_text(id, str)` - Set an element's `textContent`
- `set_text_int(id, n)` - Set an element's `textContent` to an integer

These functions work in WebAssembly by bridging to JavaScript's console/DOM.

Templates can bind events directly to exported C functions:

```techc
template {
  <button on:click={increment}>Increment</button>
}
```

See `examples/` for counter, todo, component import, and nested component examples.

## Example: Todo App

```techc
// main.techc
import "./main.css"
import TodoList from "./src/todo.techc"

template {
  <div id="app">
    <h1>My Todos</h1>
    <TodoList />
  </div>
}
```

```techc
// src/todo.techc
#include "techc.h"

#define MAX_TODOS 100

typedef struct {
  char text[256];
  int done;
} Todo;

Todo todos[MAX_TODOS];
int todo_count = 0;

void add_todo(const char *text) {
  if (todo_count < MAX_TODOS) {
    strncpy(todos[todo_count].text, text, 255);
    todos[todo_count].done = 0;
    todo_count++;
  }
}

void toggle_todo(int index) {
  if (index >= 0 && index < todo_count) {
    todos[index].done = !todos[index].done;
  }
}

template {
  <div class="todo-list">
    <input type="text" id="todo-input" placeholder="Add todo...">
    <button id="add-btn">Add</button>
    <ul id="todos"></ul>
  </div>
}

script {
  // WASM bridge and DOM manipulation
}
```

## Requirements

- clang with wasm32 target
- make

## Contributing

TechC is designed to be simple and focused. Contributions welcome!

## License

MIT

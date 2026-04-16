#!/usr/bin/env python3
"""
TechC Language Server Protocol (LSP) implementation
Provides code completion, diagnostics, and syntax highlighting for .techc files
"""

import json
import sys
import re
from typing import Dict, List, Optional

class TechCLSP:
    def __init__(self):
        self.documents = {}
        self.initialized = False
        
    def log(self, message):
        """Log to stderr for debugging"""
        print(f"[TechC LSP] {message}", file=sys.stderr)
        
    def send_response(self, id, result):
        """Send JSON-RPC response"""
        response = {
            "jsonrpc": "2.0",
            "id": id,
            "result": result
        }
        content = json.dumps(response)
        sys.stdout.write(f"Content-Length: {len(content)}\r\n\r\n{content}")
        sys.stdout.flush()
        
    def send_notification(self, method, params):
        """Send JSON-RPC notification"""
        notification = {
            "jsonrpc": "2.0",
            "method": method,
            "params": params
        }
        content = json.dumps(notification)
        sys.stdout.write(f"Content-Length: {len(content)}\r\n\r\n{content}")
        sys.stdout.flush()
        
    def parse_techc(self, text: str) -> Dict:
        """Parse .techc file and extract blocks"""
        result = {
            "imports": [],
            "c_code": [],
            "template": None,
            "script": None,
            "errors": []
        }
        
        # Extract imports
        import_pattern = r'import\s+(?:(\w+)\s+from\s+)?"([^"]+)"'
        for match in re.finditer(import_pattern, text):
            component_name = match.group(1)
            path = match.group(2)
            result["imports"].append({
                "name": component_name,
                "path": path,
                "line": text[:match.start()].count('\n')
            })
        
        # Extract template block
        template_match = re.search(r'template\s*\{(.*?)\}', text, re.DOTALL)
        if template_match:
            result["template"] = {
                "content": template_match.group(1),
                "start": text[:template_match.start()].count('\n'),
                "end": text[:template_match.end()].count('\n')
            }
        
        # Extract script block
        script_match = re.search(r'script\s*\{(.*?)\}', text, re.DOTALL)
        if script_match:
            result["script"] = {
                "content": script_match.group(1),
                "start": text[:script_match.start()].count('\n'),
                "end": text[:script_match.end()].count('\n')
            }
        
        # Check for common errors
        if '#include' in text and 'include "techc.h"' not in text:
            # Missing # before include
            for i, line in enumerate(text.split('\n')):
                if 'include "techc.h"' in line and not line.strip().startswith('#'):
                    result["errors"].append({
                        "line": i,
                        "message": "Missing '#' before include directive",
                        "severity": 1  # Error
                    })
        
        return result
        
    def get_completions(self, uri: str, line: int, character: int) -> List[Dict]:
        """Provide code completions"""
        completions = []
        
        if uri not in self.documents:
            return completions
            
        text = self.documents[uri]
        lines = text.split('\n')
        
        if line >= len(lines):
            return completions
            
        current_line = lines[line]
        
        # Import completions
        if current_line.strip().startswith('import'):
            completions.extend([
                {
                    "label": 'import "./file.css"',
                    "kind": 9,  # File
                    "detail": "Import CSS file",
                    "insertText": 'import "./file.css"'
                },
                {
                    "label": 'import Component from "./file.techc"',
                    "kind": 7,  # Class
                    "detail": "Import TechC component",
                    "insertText": 'import ${1:Component} from "./${2:file}.techc"',
                    "insertTextFormat": 2  # Snippet
                }
            ])
        
        # C function completions
        completions.extend([
            {
                "label": "printf",
                "kind": 3,  # Function
                "detail": "void printf(const char *fmt, ...)",
                "documentation": "Print formatted output (from techc.h)"
            },
            {
                "label": "print",
                "kind": 3,
                "detail": "void print(const char *str)",
                "documentation": "Print string (from techc.h)"
            },
            {
                "label": "println",
                "kind": 3,
                "detail": "void println(const char *str)",
                "documentation": "Print string with newline (from techc.h)"
            },
            {
                "label": "print_int",
                "kind": 3,
                "detail": "void print_int(int n)",
                "documentation": "Print integer (from techc.h)"
            },
            {
                "label": "set_text",
                "kind": 3,
                "detail": "void set_text(const char *id, const char *text)",
                "documentation": "Set an element's textContent (from techc.h)"
            },
            {
                "label": "set_text_int",
                "kind": 3,
                "detail": "void set_text_int(const char *id, int n)",
                "documentation": "Set an element's textContent to an integer (from techc.h)"
            },
            {
                "label": "signal",
                "kind": 14,
                "detail": "signal marker",
                "documentation": "Marker for future reactive state support"
            }
        ])
        
        # Block completions
        if not any(keyword in current_line for keyword in ['template', 'script', 'import']):
            completions.extend([
                {
                    "label": "template",
                    "kind": 14,  # Keyword
                    "detail": "Template block",
                    "insertText": "template {\n  $0\n}",
                    "insertTextFormat": 2
                },
                {
                    "label": "script",
                    "kind": 14,
                    "detail": "Script block",
                    "insertText": "script {\n  $0\n}",
                    "insertTextFormat": 2
                },
                {
                    "label": "on:click",
                    "kind": 14,
                    "detail": "Template event binding",
                    "insertText": "on:click={${1:handler}}",
                    "insertTextFormat": 2
                }
            ])
        
        return completions
        
    def get_diagnostics(self, uri: str) -> List[Dict]:
        """Get diagnostics for a document"""
        if uri not in self.documents:
            return []
            
        text = self.documents[uri]
        parsed = self.parse_techc(text)
        
        diagnostics = []
        
        for error in parsed["errors"]:
            diagnostics.append({
                "range": {
                    "start": {"line": error["line"], "character": 0},
                    "end": {"line": error["line"], "character": 100}
                },
                "severity": error["severity"],
                "message": error["message"],
                "source": "techc"
            })
        
        return diagnostics
        
    def handle_initialize(self, id, params):
        """Handle initialize request"""
        self.log("Initializing TechC LSP")
        self.initialized = True
        
        result = {
            "capabilities": {
                "textDocumentSync": 1,  # Full sync
                "completionProvider": {
                    "triggerCharacters": [".", "/", '"', "<"]
                },
                "hoverProvider": True,
                "definitionProvider": True
            },
            "serverInfo": {
                "name": "techc-lsp",
                "version": "1.0.0"
            }
        }
        
        self.send_response(id, result)
        
    def handle_text_document_did_open(self, params):
        """Handle document open"""
        uri = params["textDocument"]["uri"]
        text = params["textDocument"]["text"]
        self.documents[uri] = text
        self.log(f"Opened document: {uri}")
        
        # Send diagnostics
        diagnostics = self.get_diagnostics(uri)
        self.send_notification("textDocument/publishDiagnostics", {
            "uri": uri,
            "diagnostics": diagnostics
        })
        
    def handle_text_document_did_change(self, params):
        """Handle document change"""
        uri = params["textDocument"]["uri"]
        changes = params["contentChanges"]
        
        if changes:
            self.documents[uri] = changes[0]["text"]
            
        # Send updated diagnostics
        diagnostics = self.get_diagnostics(uri)
        self.send_notification("textDocument/publishDiagnostics", {
            "uri": uri,
            "diagnostics": diagnostics
        })
        
    def handle_completion(self, id, params):
        """Handle completion request"""
        uri = params["textDocument"]["uri"]
        position = params["position"]
        
        completions = self.get_completions(uri, position["line"], position["character"])
        
        self.send_response(id, {
            "isIncomplete": False,
            "items": completions
        })
        
    def handle_message(self, message):
        """Handle incoming JSON-RPC message"""
        method = message.get("method")
        id = message.get("id")
        params = message.get("params", {})
        
        if method == "initialize":
            self.handle_initialize(id, params)
        elif method == "initialized":
            pass  # Notification, no response needed
        elif method == "textDocument/didOpen":
            self.handle_text_document_did_open(params)
        elif method == "textDocument/didChange":
            self.handle_text_document_did_change(params)
        elif method == "textDocument/completion":
            self.handle_completion(id, params)
        elif method == "shutdown":
            self.send_response(id, None)
        elif method == "exit":
            sys.exit(0)
        else:
            self.log(f"Unhandled method: {method}")
            
    def run(self):
        """Main loop"""
        self.log("TechC LSP Server starting...")
        
        while True:
            # Read headers
            headers = {}
            while True:
                line = sys.stdin.readline()
                if line == '\r\n' or line == '\n':
                    break
                key, value = line.split(':', 1)
                headers[key.strip()] = value.strip()
            
            # Read content
            content_length = int(headers.get('Content-Length', 0))
            if content_length == 0:
                continue
                
            content = sys.stdin.read(content_length)
            
            try:
                message = json.loads(content)
                self.handle_message(message)
            except Exception as e:
                self.log(f"Error handling message: {e}")

if __name__ == "__main__":
    lsp = TechCLSP()
    lsp.run()

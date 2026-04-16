import * as vscode from 'vscode';
import * as path from 'path';
import {
  LanguageClient,
  LanguageClientOptions,
  ServerOptions,
} from 'vscode-languageclient/node';

let client: LanguageClient;

export function activate(context: vscode.ExtensionContext) {
  console.log('TechC extension activated');

  // Get configuration
  const config = vscode.workspace.getConfiguration('techc');
  const lspPath = config.get<string>('lspPath', 'techc-lsp.py');
  const compilerPath = config.get<string>('compilerPath', 'techc');

  // Setup LSP client
  const serverOptions: ServerOptions = {
    command: lspPath,
    args: [],
  };

  const clientOptions: LanguageClientOptions = {
    documentSelector: [{ scheme: 'file', language: 'techc' }],
    synchronize: {
      fileEvents: vscode.workspace.createFileSystemWatcher('**/*.techc'),
    },
  };

  client = new LanguageClient(
    'techc',
    'TechC Language Server',
    serverOptions,
    clientOptions
  );

  client.start();

  // Register commands
  context.subscriptions.push(
    vscode.commands.registerCommand('techc.build', async () => {
      const terminal = vscode.window.createTerminal('TechC Build');
      terminal.show();
      terminal.sendText(`${compilerPath} build`);
    })
  );

  context.subscriptions.push(
    vscode.commands.registerCommand('techc.dev', async () => {
      const terminal = vscode.window.createTerminal('TechC Dev Server');
      terminal.show();
      terminal.sendText(`${compilerPath} dev`);
    })
  );

  context.subscriptions.push(
    vscode.commands.registerCommand('techc.compile', async () => {
      const editor = vscode.window.activeTextEditor;
      if (!editor) {
        vscode.window.showErrorMessage('No active editor');
        return;
      }

      const filePath = editor.document.uri.fsPath;
      const terminal = vscode.window.createTerminal('TechC Compile');
      terminal.show();
      terminal.sendText(`${compilerPath} compile "${filePath}"`);
    })
  );

  // Status bar item
  const statusBarItem = vscode.window.createStatusBarItem(
    vscode.StatusBarAlignment.Right,
    100
  );
  statusBarItem.text = '$(rocket) TechC';
  statusBarItem.tooltip = 'TechC Language Support';
  statusBarItem.show();
  context.subscriptions.push(statusBarItem);
}

export function deactivate(): Thenable<void> | undefined {
  if (!client) {
    return undefined;
  }
  return client.stop();
}

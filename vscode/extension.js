"use strict";

const vscode = require("vscode");
const panelView = "shinchangseopPopcat.panelView";

const expressions = [
  { label: "Original", id: "original", closed: "closed.png", open: "open.png" },
  { label: "Smiling", id: "happy", closed: "happy-closed.png", open: "happy-open.png" },
  { label: "Surprised", id: "surprised", closed: "surprised-closed.png", open: "surprised-open.png" },
  { label: "Smug", id: "smug", closed: "smug-closed.png", open: "smug-open.png" },
  { label: "Worried", id: "worried", closed: "worried-closed.png", open: "worried-open.png" },
  { label: "Sleepy", id: "sleepy", closed: "sleepy-closed.png", open: "sleepy-open.png" },
];
const expressionKey = "shinchangseopPopcat.expression";

function avatarHtml(webview, media, expression) {
  const stored = vscode.workspace.getConfiguration("shinchangseopPopcat").get("avatarSize", 92);
  const size = Number.isFinite(stored) ? Math.max(20, Math.min(100, stored)) : 92;
  const asset = name => webview.asWebviewUri(vscode.Uri.joinPath(media, name));
  return `<!doctype html>
<html lang="en">
<head>
  <meta charset="utf-8">
  <meta name="viewport" content="width=device-width, initial-scale=1">
  <meta http-equiv="Content-Security-Policy" content="default-src 'none'; img-src ${webview.cspSource}; style-src ${webview.cspSource}; script-src ${webview.cspSource};">
  <link rel="stylesheet" href="${asset("avatar.css")}">
  <title>God Changseop</title>
</head>
<body>
  <div id="avatar" data-size="${size}" role="img" aria-label="God Changseop avatar">
    <img id="closed" src="${asset(expression.closed)}" alt="">
    <img id="open" src="${asset(expression.open)}" alt="">
  </div>
  <script src="${asset("avatar.js")}"></script>
</body>
</html>`;
}

function activate(context) {
  let editorPanel;
  let dockView;
  let expression = expressions.find(item => item.id === context.globalState.get(expressionKey)) ?? expressions[0];
  const media = vscode.Uri.joinPath(context.extensionUri, "media");
  const options = { enableScripts: true, localResourceRoots: [media] };

  function draw(view) {
    view.webview.html = avatarHtml(view.webview, media, expression);
  }

  context.subscriptions.push(
    vscode.window.registerWebviewViewProvider(panelView, {
      resolveWebviewView(view) {
        dockView = view;
        view.webview.options = options;
        draw(view);
        view.onDidDispose(() => {
          if (dockView === view) dockView = undefined;
        });
      },
    }),
    vscode.commands.registerCommand("shinchangseopPopcat.open", () => {
      if (editorPanel) {
        editorPanel.reveal(editorPanel.viewColumn, true);
        return;
      }
      editorPanel = vscode.window.createWebviewPanel("shinchangseopPopcat.avatar", "God Changseop", {
        viewColumn: vscode.ViewColumn.Beside,
        preserveFocus: true
      }, options);
      draw(editorPanel);
      editorPanel.onDidDispose(() => {
        editorPanel = undefined;
      });
    }),
    vscode.commands.registerCommand("shinchangseopPopcat.openPanel", () => {
      if (dockView) return dockView.show(true);
      return vscode.commands.executeCommand(panelView + ".focus");
    }),
    vscode.commands.registerCommand("shinchangseopPopcat.changeExpression", async () => {
      const next = await vscode.window.showQuickPick(
        expressions.map(item => ({ ...item, description: item.id === expression.id ? "Current" : undefined })),
        { placeHolder: "Choose an expression" }
      );
      if (!next || next.id === expression.id) return;
      expression = next;
      for (const view of [editorPanel, dockView]) {
        if (view) draw(view);
      }
      await context.globalState.update(expressionKey, expression.id);
    }),
    vscode.workspace.onDidChangeConfiguration(event => {
      if (!event.affectsConfiguration("shinchangseopPopcat.avatarSize")) return;
      for (const view of [editorPanel, dockView]) {
        if (view) draw(view);
      }
    }),
    vscode.workspace.onDidChangeTextDocument(event => {
      if (event.contentChanges.length === 0 ||
          vscode.window.activeTextEditor?.document !== event.document) return;
      for (const view of [editorPanel, dockView]) {
        if (view?.visible) void view.webview.postMessage({ type: "pop" });
      }
    }),
    { dispose() { editorPanel?.dispose(); } },
  );
}

module.exports = { activate };

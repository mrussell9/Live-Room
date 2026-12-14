// Loads a page in WebKit (the engine every iPhone browser uses) at phone size, in a window kept off screen,
// runs steps from a JSON file and saves pictures. Used by page.py.   wk <url> <steps.json>
// steps: {"js": "..."} (prints what it returns), {"wait": seconds}, {"shot": "file.png"}, {"size": [w, h]}
import Cocoa
import WebKit

let args = CommandLine.arguments
let url = URL(string: args[1])!
let steps = try! JSONSerialization.jsonObject(with: Data(contentsOf: URL(fileURLWithPath: args[2]))) as! [[String: Any]]

let app = NSApplication.shared
app.setActivationPolicy(.prohibited)

let config = WKWebViewConfiguration()
let helpers = """
window.__errors = [];
window.addEventListener('error', e => window.__errors.push(String(e.message) + ' @' + e.lineno));
window.addEventListener('unhandledrejection', e => window.__errors.push('promise: ' + (e.reason && e.reason.message || e.reason)));
// console.error is an error of the page too; console.warn is kept apart (window.__warn)
window.__warn = [];
(() => { const ce = console.error, cw = console.warn;
  console.error = function (...a) { window.__errors.push('console.error: ' + a.map(String).join(' ')); ce.apply(console, a); };
  console.warn = function (...a) { window.__warn.push(a.map(String).join(' ')); cw.apply(console, a); }; })();
// one finger, as pointer events: down at the first point, through the rest, up (a single point is a tap)
window.__touch = async function (points, pause) {
  const fire = (node, type, x, y) => node.dispatchEvent(new PointerEvent(type, { bubbles: true, cancelable: true, composed: true, pointerId: 7, pointerType: 'touch', isPrimary: true, clientX: x, clientY: y, button: 0, buttons: type === 'pointerup' ? 0 : 1 }));
  const node = document.elementFromPoint(points[0][0], points[0][1]) || document.body;
  fire(node, 'pointerdown', points[0][0], points[0][1]);
  for (const p of points.slice(1)) { await new Promise(r => setTimeout(r, pause || 30)); fire(node, 'pointermove', p[0], p[1]); }
  await new Promise(r => setTimeout(r, pause || 30));
  const last = points[points.length - 1];
  fire(node, 'pointerup', last[0], last[1]);
  if (points.length === 1) node.dispatchEvent(new MouseEvent('click', { bubbles: true, cancelable: true, clientX: last[0], clientY: last[1] }));
};
"""
config.userContentController.addUserScript(WKUserScript(source: helpers, injectionTime: .atDocumentStart, forMainFrameOnly: true))
let web = WKWebView(frame: NSRect(x: 0, y: 0, width: 390, height: 844), configuration: config)
web.customUserAgent = "Mozilla/5.0 (iPhone; CPU iPhone OS 17_0 like Mac OS X) AppleWebKit/605.1.15 (KHTML, like Gecko) FxiOS/130.0 Mobile/15E148 Safari/605.1.15"
let window = NSWindow(contentRect: NSRect(x: -5000, y: -5000, width: 390, height: 844), styleMask: [.borderless], backing: .buffered, defer: false)
window.contentView = web
window.orderBack(nil)

func run(_ index: Int) {
    if index >= steps.count { exit(0) }
    let step = steps[index]
    let next = { run(index + 1) }
    if let js = step["js"] as? String {
        web.callAsyncJavaScript(js, arguments: [:], in: nil, in: .page) { result in
            switch result {
            case .success(let value): if !(value is NSNull) { print(value) }
            case .failure(let error): print("JS ERROR:", (error as NSError).userInfo["WKJavaScriptExceptionMessage"] ?? error.localizedDescription)
            }
            next()
        }
    } else if let seconds = step["wait"] as? Double {
        DispatchQueue.main.asyncAfter(deadline: .now() + seconds, execute: next)
    } else if let size = step["size"] as? [Double] {
        window.setContentSize(NSSize(width: size[0], height: size[1]))
        web.frame = NSRect(x: 0, y: 0, width: size[0], height: size[1])
        DispatchQueue.main.asyncAfter(deadline: .now() + 0.4, execute: next)
    } else if let file = step["shot"] as? String {
        let snap = WKSnapshotConfiguration()
        snap.afterScreenUpdates = true
        web.takeSnapshot(with: snap) { image, _ in
            if let image = image, let tiff = image.tiffRepresentation, let rep = NSBitmapImageRep(data: tiff), let png = rep.representation(using: .png, properties: [:]) {
                try? png.write(to: URL(fileURLWithPath: file))
                print("picture:", file)
            } else { print("PICTURE FAILED") }
            next()
        }
    } else { next() }
}

class Loader: NSObject, WKNavigationDelegate {
    func webView(_ webView: WKWebView, didFinish navigation: WKNavigation!) { DispatchQueue.main.asyncAfter(deadline: .now() + 1.0) { run(0) } }
    func webView(_ webView: WKWebView, didFailProvisionalNavigation navigation: WKNavigation!, withError error: Error) { print("LOAD FAILED", error.localizedDescription); exit(1) }
}
let loader = Loader()
web.navigationDelegate = loader
web.load(URLRequest(url: url))
DispatchQueue.main.asyncAfter(deadline: .now() + 170) { print("TIMEOUT"); exit(2) }
app.run()

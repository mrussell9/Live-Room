import SwiftUI
import WebKit

/// The room's own page, full screen. The page can ask the phone for a tap you can feel, and to go back to the
/// list of rooms: window.webkit.messageHandlers.liveroom.postMessage({ do: "haptic" | "tick" | "bump" | "rooms" }).
struct RoomView: UIViewRepresentable {
    let url: URL
    @ObservedObject var session: Session

    func makeCoordinator() -> Coordinator { Coordinator(session: session) }

    func makeUIView(context: Context) -> WKWebView {
        let setup = WKWebViewConfiguration()
        setup.userContentController.add(context.coordinator, name: "liveroom")
        setup.allowsInlineMediaPlayback = true

        let view = WKWebView(frame: .zero, configuration: setup)
        view.navigationDelegate = context.coordinator
        view.backgroundColor = UIColor(red: 0.082, green: 0.090, blue: 0.110, alpha: 1)
        view.scrollView.backgroundColor = view.backgroundColor
        view.scrollView.bounces = false
        view.allowsBackForwardNavigationGestures = false
        view.load(URLRequest(url: url, cachePolicy: .reloadIgnoringLocalCacheData, timeoutInterval: 8))
        return view
    }

    func updateUIView(_ view: WKWebView, context: Context) {}

    final class Coordinator: NSObject, WKNavigationDelegate, WKScriptMessageHandler {
        let session: Session
        private let tap = UIImpactFeedbackGenerator(style: .medium)
        private let tick = UISelectionFeedbackGenerator()
        private let bump = UIImpactFeedbackGenerator(style: .rigid)

        init(session: Session) { self.session = session }

        func userContentController(_ controller: WKUserContentController, didReceive message: WKScriptMessage) {
            guard let body = message.body as? [String: Any], let what = body["do"] as? String else { return }
            if what == "haptic" { tap.impactOccurred() }
            if what == "tick" { tick.selectionChanged(); tick.prepare() }     // a knob passing a notch
            if what == "bump" { bump.impactOccurred() }                      // a knob reaching its end
            if what == "rooms" { session.leave() }
        }

        // The page is the room's and nothing else: a link to anywhere else opens in the browser.
        func webView(_ webView: WKWebView, decidePolicyFor action: WKNavigationAction, decisionHandler: @escaping (WKNavigationActionPolicy) -> Void) {
            if let target = action.request.url, let home = webView.url ?? Optional(target),
               action.navigationType == .linkActivated, target.host != home.host {
                UIApplication.shared.open(target)
                decisionHandler(.cancel)
            } else {
                decisionHandler(.allow)
            }
        }

        func webView(_ webView: WKWebView, didFailProvisionalNavigation navigation: WKNavigation!, withError error: Error) {
            session.leave(because: "Couldn't reach that room. Is Live Room open on the Mac, and is this phone on the same Wi-Fi?")
        }
    }
}

import CryptoKit
import Foundation
import Security

private final class CalendarRedirectPolicy: NSObject, URLSessionTaskDelegate {
    func urlSession(_ session: URLSession, task: URLSessionTask,
                    willPerformHTTPRedirection response: HTTPURLResponse,
                    newRequest request: URLRequest,
                    completionHandler: @escaping (URLRequest?) -> Void) {
        completionHandler(nil)
    }
}

@objc(ATCalendarGoogleTransport)
public final class CalendarGoogleTransport: NSObject {
    // The process owns the session. Calendar's worker owns and cancels each active task.
    private static let session: URLSession = {
        let configuration = URLSessionConfiguration.ephemeral
        configuration.timeoutIntervalForRequest = 12
        configuration.timeoutIntervalForResource = 30
        configuration.httpShouldSetCookies = false
        configuration.urlCredentialStorage = nil
        return URLSession(configuration: configuration, delegate: CalendarRedirectPolicy(),
                          delegateQueue: nil)
    }()

    @objc(taskForRequest:completion:)
    public static func task(for request: URLRequest,
                     completion: @escaping (Data?, Int) -> Void) -> URLSessionDataTask {
        session.dataTask(with: request) { data, response, error in
            if let error {
                let nativeError = error as NSError
                if nativeError.domain != NSURLErrorDomain || nativeError.code != NSURLErrorCancelled {
                    NSLog("Calendar: HTTPS request failed (Foundation error %ld).", nativeError.code)
                }
                completion(nil, 0)
                return
            }
            guard let status = (response as? HTTPURLResponse)?.statusCode, let data else {
                NSLog("Calendar: HTTPS request did not return an HTTP response with a body.")
                completion(nil, 0)
                return
            }
            guard data.count <= 4 * 1024 * 1024 else {
                NSLog("Calendar: HTTPS response exceeded the Calendar payload limit.")
                completion(nil, 0)
                return
            }
            completion(data, status)
        }
    }

    @objc(randomOAuthValue)
    public static func randomOAuthValue() -> String? {
        var bytes = [UInt8](repeating: 0, count: 32)
        let status = bytes.withUnsafeMutableBytes {
            SecRandomCopyBytes(kSecRandomDefault, $0.count, $0.baseAddress!)
        }
        guard status == errSecSuccess else {
            NSLog("Calendar: system random source failed (OSStatus %d).", status)
            return nil
        }
        return base64URL(Data(bytes))
    }

    @objc(challengeForVerifier:)
    public static func challenge(for verifier: String) -> String {
        base64URL(Data(SHA256.hash(data: Data(verifier.utf8))))
    }

    private static func base64URL(_ data: Data) -> String {
        data.base64EncodedString()
            .replacingOccurrences(of: "+", with: "-")
            .replacingOccurrences(of: "/", with: "_")
            .replacingOccurrences(of: "=", with: "")
    }
}

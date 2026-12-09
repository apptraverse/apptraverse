import Foundation
import UserNotifications
#if os(macOS)
import AppKit
#else
import UIKit
#endif

// Runtime OS callbacks only: no device token enters a native UI Event, graph,
// publication, console message or diagnostic recording.
final class EditorPush:NSObject,UNUserNotificationCenterDelegate{
    private let register:(String)->Void
    private var started=false
    init(register:@escaping(String)->Void){self.register=register}
    private var environment:String?{
        guard let value=Bundle.main.object(forInfoDictionaryKey:"ATPushEnvironment") as? String,
              ["sandbox","production"].contains(value) else{return nil}
        return value
    }
    func start(){
        guard !started,environment != nil else{return};started=true
        let center=UNUserNotificationCenter.current();center.delegate=self
        center.requestAuthorization(options:[.alert,.sound,.badge]){granted,_ in
            guard granted else{return}
            DispatchQueue.main.async{
#if os(macOS)
                NSApplication.shared.registerForRemoteNotifications()
#else
                UIApplication.shared.registerForRemoteNotifications()
#endif
            }
        }
    }
    func token(_ data:Data){
        guard let environment,let topic=Bundle.main.bundleIdentifier else{return}
        register(environment+"|"+topic+"|"+data.map{String(format:"%02x",$0)}.joined())
    }
    func active(){
        guard environment != nil else{return}
        UNUserNotificationCenter.current().removeAllDeliveredNotifications()
    }
    func userNotificationCenter(_ center:UNUserNotificationCenter,willPresent notification:UNNotification,
        withCompletionHandler completion:@escaping(UNNotificationPresentationOptions)->Void){completion([])}
    func userNotificationCenter(_ center:UNUserNotificationCenter,didReceive response:UNNotificationResponse,
        withCompletionHandler completion:@escaping()->Void){active();completion()}
}
#if os(macOS)
@available(macOS 15.0,*)
final class EditorApplicationDelegate:NSObject,NSApplicationDelegate{
    weak var presenter:EditorPresenter?
    func applicationDidFinishLaunching(_ notification:Notification){NSApp.setActivationPolicy(.regular)}
    func application(_ application:NSApplication,didRegisterForRemoteNotificationsWithDeviceToken token:Data){presenter?.push.token(token)}
    func applicationDidBecomeActive(_ notification:Notification){presenter?.push.active()}
    func applicationWillTerminate(_ notification:Notification){presenter?.stop()}
    func applicationShouldTerminateAfterLastWindowClosed(_ sender:NSApplication)->Bool{true}
}
#else
@available(iOS 18.0,*)
final class EditorApplicationDelegate:NSObject,UIApplicationDelegate{
    weak var presenter:EditorPresenter?
    func application(_ application:UIApplication,didRegisterForRemoteNotificationsWithDeviceToken token:Data){presenter?.push.token(token)}
    func applicationDidBecomeActive(_ application:UIApplication){presenter?.push.active()}
    func applicationWillTerminate(_ application:UIApplication){presenter?.stop()}
}
#endif

#import <AuthenticationServices/AuthenticationServices.h>
#import <UIKit/UIKit.h>
#import <Security/Security.h>
#import <CommonCrypto/CommonDigest.h>
#include "EditorGoogle.h"
#include <memory>

using apptraverse::example::shared_editor::GoogleInteractiveCompletion;
static NSString* String(std::string const& value){return [[NSString alloc]initWithBytes:value.data() length:value.size() encoding:NSUTF8StringEncoding];}
static NSString* Base64Url(NSData* bytes){
  return [[[[bytes base64EncodedStringWithOptions:0]stringByReplacingOccurrencesOfString:@"+" withString:@"-"]
      stringByReplacingOccurrencesOfString:@"/" withString:@"_"]stringByReplacingOccurrencesOfString:@"=" withString:@""];
}
static NSString* Random(){unsigned char bytes[32];if(SecRandomCopyBytes(kSecRandomDefault,sizeof(bytes),bytes)!=errSecSuccess)return nil;return Base64Url([NSData dataWithBytes:bytes length:sizeof(bytes)]);}
static NSString* Form(NSArray<NSURLQueryItem*>* items){
  NSMutableArray* values=[NSMutableArray array];
  NSCharacterSet* safe=[NSCharacterSet characterSetWithCharactersInString:@"ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789-._~"];
  for(NSURLQueryItem* item in items)[values addObject:[NSString stringWithFormat:@"%@=%@",[item.name stringByAddingPercentEncodingWithAllowedCharacters:safe],[item.value stringByAddingPercentEncodingWithAllowedCharacters:safe]]];
  return [values componentsJoinedByString:@"&"];
}
@interface ATEditorGoogle : NSObject<ASWebAuthenticationPresentationContextProviding,NSURLSessionTaskDelegate>
- (void)start:(NSString*)client nonce:(NSString*)nonce completion:(GoogleInteractiveCompletion)completion;
- (void)cancel;
@end
@implementation ATEditorGoogle {
  ASWebAuthenticationSession* browser;
  NSURLSession* exchange;
  GoogleInteractiveCompletion completed;
  NSUInteger generation;
  __weak UIWindow* window;
}
- (void)finish:(std::string)proof error:(std::string)error {
  browser=nil;[exchange finishTasksAndInvalidate];exchange=nil;
  auto callback=std::move(completed);completed={};
  if(callback)callback({std::move(proof),std::move(error)});
}
- (void)cancel {++generation;[browser cancel];browser=nil;[exchange invalidateAndCancel];exchange=nil;completed={};window=nil;}
- (ASPresentationAnchor)presentationAnchorForWebAuthenticationSession:(ASWebAuthenticationSession*)session {return window;}
- (void)URLSession:(NSURLSession*)session task:(NSURLSessionTask*)task willPerformHTTPRedirection:(NSHTTPURLResponse*)response newRequest:(NSURLRequest*)request completionHandler:(void (^)(NSURLRequest*))completionHandler {completionHandler(nil);}
- (void)start:(NSString*)client nonce:(NSString*)nonce completion:(GoogleInteractiveCompletion)callback {
  [self cancel];completed=std::move(callback);NSUInteger attempt=generation;
  for(UIScene* scene in UIApplication.sharedApplication.connectedScenes){
    if(scene.activationState!=UISceneActivationStateForegroundActive||![scene isKindOfClass:UIWindowScene.class])continue;
    for(UIWindow* candidate in ((UIWindowScene*)scene).windows)if(candidate.isKeyWindow){window=candidate;break;}
    if(window)break;
  }
  NSString* state=Random();NSString* verifier=Random();
  if(!window||!state||!verifier){[self finish:std::string{} error:"Google sign-in could not open its system browser"];return;}
  if(nonce.length!=64||[nonce rangeOfCharacterFromSet:[[NSCharacterSet characterSetWithCharactersInString:@"0123456789abcdef"]invertedSet]].location!=NSNotFound){
    [self finish:std::string{} error:"Google sign-in challenge was rejected"];return;
  }
  // The authority supplies the actual iOS client. Use its reverse client-ID
  // scheme and the documented native /oauth2redirect path (single slash).
  NSArray* parts=[client componentsSeparatedByString:@"."];
  NSString* scheme=[[[parts reverseObjectEnumerator]allObjects]componentsJoinedByString:@"."];
  NSString* redirect=[scheme stringByAppendingString:@":/oauth2redirect"];
  unsigned char hash[CC_SHA256_DIGEST_LENGTH];NSData* raw=[verifier dataUsingEncoding:NSASCIIStringEncoding];
  CC_SHA256(raw.bytes,(CC_LONG)raw.length,hash);
  NSString* challenge=Base64Url([NSData dataWithBytes:hash length:sizeof(hash)]);
  NSURLComponents* authorize=[NSURLComponents componentsWithString:@"https://accounts.google.com/o/oauth2/v2/auth"];
  authorize.queryItems=@[[NSURLQueryItem queryItemWithName:@"client_id" value:client],
    [NSURLQueryItem queryItemWithName:@"redirect_uri" value:redirect],
    [NSURLQueryItem queryItemWithName:@"response_type" value:@"code"],
    [NSURLQueryItem queryItemWithName:@"scope" value:@"openid email profile"],
    [NSURLQueryItem queryItemWithName:@"nonce" value:nonce],
    [NSURLQueryItem queryItemWithName:@"state" value:state],
    [NSURLQueryItem queryItemWithName:@"code_challenge" value:challenge],
    [NSURLQueryItem queryItemWithName:@"code_challenge_method" value:@"S256"]];
  __weak ATEditorGoogle* weakSelf=self;
  browser=[[ASWebAuthenticationSession alloc]initWithURL:authorize.URL callbackURLScheme:scheme completionHandler:^(NSURL* url,NSError* error){
    dispatch_async(dispatch_get_main_queue(),^{
      ATEditorGoogle* self=weakSelf;if(!self||attempt!=self->generation)return;
      if(error||!url){[self finish:std::string{} error:"Google sign-in cancelled"];return;}
      if(url.absoluteString.length>16384||url.fragment.length){[self finish:std::string{} error:"Google sign-in callback was rejected"];return;}
      NSURLComponents* returned=[NSURLComponents componentsWithURL:url resolvingAgainstBaseURL:NO];
      NSMutableDictionary* fields=[NSMutableDictionary dictionary];BOOL duplicate=NO;
      for(NSURLQueryItem* item in returned.queryItems){if(fields[item.name])duplicate=YES;fields[item.name]=item.value?:@"";}
      NSString* code=fields[@"code"];
      if(duplicate||![url.scheme isEqualToString:scheme]||url.host.length||![url.path isEqualToString:@"/oauth2redirect"]||
          ![fields[@"state"]isEqualToString:state]||fields[@"error"]||!code.length||code.length>8192){
        [self finish:std::string{} error:"Google sign-in callback was rejected"];return;
      }
      NSString* body=Form(@[[NSURLQueryItem queryItemWithName:@"client_id" value:client],
        [NSURLQueryItem queryItemWithName:@"code" value:code],[NSURLQueryItem queryItemWithName:@"code_verifier" value:verifier],
        [NSURLQueryItem queryItemWithName:@"redirect_uri" value:redirect],[NSURLQueryItem queryItemWithName:@"grant_type" value:@"authorization_code"]]);
      NSMutableURLRequest* request=[NSMutableURLRequest requestWithURL:[NSURL URLWithString:@"https://oauth2.googleapis.com/token"] cachePolicy:NSURLRequestReloadIgnoringLocalCacheData timeoutInterval:30];
      request.HTTPMethod=@"POST";request.HTTPBody=[body dataUsingEncoding:NSUTF8StringEncoding];
      [request setValue:@"application/x-www-form-urlencoded" forHTTPHeaderField:@"Content-Type"];
      NSURLSessionConfiguration* config=NSURLSessionConfiguration.ephemeralSessionConfiguration;
      config.URLCache=nil;config.HTTPCookieStorage=nil;config.URLCredentialStorage=nil;
      self->exchange=[NSURLSession sessionWithConfiguration:config delegate:self delegateQueue:nil];
      [[self->exchange dataTaskWithRequest:request completionHandler:^(NSData* data,NSURLResponse* response,NSError* error){
        dispatch_async(dispatch_get_main_queue(),^{
          ATEditorGoogle* self=weakSelf;if(!self||attempt!=self->generation)return;
          if(error||![response isKindOfClass:NSHTTPURLResponse.class]||((NSHTTPURLResponse*)response).statusCode!=200||!data.length||data.length>65536){[self finish:std::string{} error:"Google token exchange did not complete"];return;}
          id json=[NSJSONSerialization JSONObjectWithData:data options:0 error:nullptr];
          id proof=[json isKindOfClass:NSDictionary.class]?json[@"id_token"]:nil;
          if(![proof isKindOfClass:NSString.class]||![proof length]||[proof length]>32768){[self finish:std::string{} error:"Google returned no identity proof"];return;}
          NSData* bytes=[proof dataUsingEncoding:NSUTF8StringEncoding];
          [self finish:std::string(static_cast<char const*>(bytes.bytes),bytes.length) error:std::string{}];
        });
      }]resume];
    });
  }];
  browser.presentationContextProvider=self;
  if(![browser start])[self finish:std::string{} error:"Google sign-in could not open its system browser"];
}
@end
namespace apptraverse::example::shared_editor {
GoogleBrowserOptions MakeIosGoogleOptions(){
  ATEditorGoogle* provider=[ATEditorGoogle new];GoogleBrowserOptions result;result.type="ios";
  result.interactive=[provider](std::string client,std::string nonce,GoogleInteractiveCompletion completion){
    auto callback=std::make_shared<GoogleInteractiveCompletion>(std::move(completion));
    auto id=String(client),challenge=String(nonce);
    dispatch_async(dispatch_get_main_queue(),^{[provider start:id nonce:challenge completion:std::move(*callback)];});
  };
  result.cancel_interactive=[provider]{dispatch_async(dispatch_get_main_queue(),^{[provider cancel];});};
  return result;
}
}

package com.apptraverse.sharededitor;

import android.os.CancellationSignal;
import androidx.credentials.Credential;
import androidx.credentials.CredentialManager;
import androidx.credentials.CredentialManagerCallback;
import androidx.credentials.ClearCredentialStateRequest;
import androidx.credentials.CustomCredential;
import androidx.credentials.GetCredentialRequest;
import androidx.credentials.GetCredentialResponse;
import androidx.credentials.exceptions.GetCredentialException;
import com.google.android.libraries.identity.googleid.GetSignInWithGoogleOption;
import com.google.android.libraries.identity.googleid.GoogleIdTokenCredential;
import java.nio.charset.StandardCharsets;
import java.util.Arrays;

// Runtime-only provider boundary. Tokens never enter a View, Bundle or model Event.
final class GoogleSignIn {
  private final MainActivity activity;
  private CancellationSignal pending;
  private long generation;
  GoogleSignIn(MainActivity activity){this.activity=activity;}
  void start(long request,String client,String nonce){
    cancel();
    final long attempt=++generation;
    if(activity.isFinishing()||activity.isDestroyed()){
      MainActivity.completeGoogle(request,new byte[0],1);return;
    }
    pending=new CancellationSignal();
    try{
      GetSignInWithGoogleOption option=new GetSignInWithGoogleOption.Builder(client).setNonce(nonce).build();
      GetCredentialRequest options=new GetCredentialRequest.Builder().addCredentialOption(option).build();
      CredentialManager.create(activity).getCredentialAsync(activity,options,pending,command->activity.runOnUiThread(command),
        new CredentialManagerCallback<GetCredentialResponse,GetCredentialException>(){
          @Override public void onResult(GetCredentialResponse result){
            if(attempt!=generation)return;
            pending=null;
            byte[] proof=new byte[0];
            try{
              Credential credential=result.getCredential();
              if(!(credential instanceof CustomCredential)||!GoogleIdTokenCredential.TYPE_GOOGLE_ID_TOKEN_CREDENTIAL.equals(credential.getType())){
                MainActivity.completeGoogle(request,proof,2);return;
              }
              String token=GoogleIdTokenCredential.createFrom(((CustomCredential)credential).getData()).getIdToken();
              if(token.length()>32768){MainActivity.completeGoogle(request,proof,2);return;}
              proof=token.getBytes(StandardCharsets.UTF_8);
              MainActivity.completeGoogle(request,proof,0);
            }catch(Exception rejected){MainActivity.completeGoogle(request,new byte[0],2);}
            finally{Arrays.fill(proof,(byte)0);}
          }
          @Override public void onError(GetCredentialException error){
            if(attempt!=generation)return;
            pending=null;MainActivity.completeGoogle(request,new byte[0],
              error instanceof androidx.credentials.exceptions.GetCredentialCancellationException?1:2);
          }
        });
    }catch(Exception unavailable){pending=null;MainActivity.completeGoogle(request,new byte[0],2);}
  }
  void cancel(){++generation;if(pending!=null){pending.cancel();pending=null;}}
  void signOut(){
    cancel();
    CredentialManager.create(activity).clearCredentialStateAsync(new ClearCredentialStateRequest(),null,
      command->activity.runOnUiThread(command),
      new CredentialManagerCallback<Void,androidx.credentials.exceptions.ClearCredentialException>(){
        @Override public void onResult(Void ignored){}
        @Override public void onError(androidx.credentials.exceptions.ClearCredentialException ignored){}
      });
  }
}

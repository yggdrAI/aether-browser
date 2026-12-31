// SPDX-FileCopyrightText: 2026 AETHER contributors
// SPDX-License-Identifier: Apache-2.0
package org.aether.browser;

import android.app.AlertDialog;
import android.content.*;
import android.content.pm.*;
import android.net.Uri;
import android.provider.Settings;
import android.widget.EditText;
import java.io.*;
import java.net.*;
import android.os.Handler;
import android.os.Looper;
import java.util.concurrent.TimeUnit;
import java.security.MessageDigest;
import java.util.*;
import java.util.concurrent.Executors;
import java.util.concurrent.Executor;
import org.json.*;

final class Updates {
    private static final Executor WORK=Executors.newSingleThreadExecutor();
    private final Browser app;
    private final SharedPreferences prefs;
    private final PackageInfo installed;
    private String repo;
    private boolean busy, pending, active;
    private final Handler timer=new Handler(Looper.getMainLooper());
    private final Runnable automatic=()->check(false);
    private Runnable deferred;
    private static final long INTERVAL=TimeUnit.HOURS.toMillis(6);
    private static final long RETRY=TimeUnit.MINUTES.toMillis(15);
    private static final int LIMIT=32*1024*1024;

    Updates(Browser app) {
        this.app=app;
        prefs=app.prefs;
        try(InputStream in=app.getAssets().open("repository")){
            installed=app.getPackageManager().getPackageInfo(app.getPackageName(),PackageManager.GET_SIGNING_CERTIFICATES);
            ByteArrayOutputStream buf=new ByteArrayOutputStream();
            copy(in,buf,256);
            repo=prefs.getString("repo",buf.toString("UTF-8"));
        } catch(Exception e){throw new IllegalStateException(e);}
    }
    void settings(){
        EditText field=new EditText(app);
        field.setHint("owner/repository");
        field.setSingleLine();
        field.setText(repo);
        new AlertDialog.Builder(app).setTitle("AETHER "+installed.versionName)
            .setMessage("Public GitHub repository for automatic checks every 6 hours while using AETHER. Leave blank to disable.")
            .setView(field).setNegativeButton("Cancel",null)
            .setPositiveButton("Save and check",(d,i)->{
                String value=field.getText().toString().trim();
                if(!value.isEmpty()&&!Queries.repository(value)){app.toast("Use owner/repository");return;}
                repo=value;
                prefs.edit().putString("repo",repo).apply();
                timer.removeCallbacks(automatic);
                if(repo.isEmpty())app.toast("Updates disabled");
                else check(true);
            }).show();
    }
    void pause(){
        active=false;
        timer.removeCallbacks(automatic);
    }
    void resume(){
        active=true;
        if(deferred!=null){
            Runnable result=deferred;
            deferred=null;
            result.run();
        } else if(pending){
            pending=false;
            if(app.getPackageManager().canRequestPackageInstalls())install();
            else app.toast("Installation permission was not granted");
        }
        schedule();
    }
    private void schedule(){
        timer.removeCallbacks(automatic);
        if(!active || busy || !Queries.repository(repo))return;
        long delay=prefs.getLong("nextCheck",0)-System.currentTimeMillis();
        timer.postDelayed(automatic,delay>INTERVAL?0:Math.max(0,delay));
    }
    private static void copy(InputStream in,OutputStream out,int limit)throws IOException{
        byte[] b=new byte[16384];
        int n;
        while((n=in.read(b))!=-1){
            if((limit-=n)<0)throw new IOException("Response too large");
            out.write(b,0,n);
        }
    }
    private static void fetch(String url,OutputStream out,int limit)throws IOException{
        HttpURLConnection conn=(HttpURLConnection)new URL(url).openConnection();
        try{
            conn.setConnectTimeout(12000);
            conn.setReadTimeout(20000);
            conn.setRequestProperty("User-Agent","AETHER-Android");
            if(conn.getResponseCode()!=200)throw new IOException("GitHub returned "+conn.getResponseCode());
            try(InputStream in=conn.getInputStream()){copy(in,out,limit);}
        } finally{conn.disconnect();}
    }
    private void finish(String source,Runnable action){
        app.runOnUiThread(()->{
            if(app.isDestroyed()||app.isFinishing())return;
            Runnable result=()->{
                busy=false;
                if(source.equals(repo))action.run();
                schedule();
            };
            if(active)result.run();
            else deferred=result;
        });
    }
    private void check(boolean manual){
        if(busy){if(manual)app.toast("Update already in progress");return;}
        if(!Queries.repository(repo))return;
        timer.removeCallbacks(automatic);
        busy=true;
        String source=repo;
        if(manual)app.toast("Checking GitHub…");
        WORK.execute(()->{
            try{
                ByteArrayOutputStream buf=new ByteArrayOutputStream();
                fetch("https://api.github.com/repos/"+source+"/releases/tags/android-current",buf,1024*1024);
                JSONArray files=new JSONObject(buf.toString("UTF-8")).getJSONArray("assets");
                int highest=0;
                String hash="";
                for(int i=0;i<files.length();i++){
                    JSONObject f=files.getJSONObject(i);
                    int code=Queries.version(f.getString("name"));
                    if(code>highest && "uploaded".equals(f.optString("state"))){
                        highest=code;
                        hash=f.optString("digest");
                    }
                }
                if(highest==0||!hash.matches("sha256:[0-9a-f]{64}"))throw new IOException();
                int code=highest;
                String digest=hash;
                finish(source,()->{
                    prefs.edit().putLong("nextCheck",System.currentTimeMillis()+INTERVAL).apply();
                    if(code<=installed.getLongVersionCode()){
                        if(manual)app.toast("AETHER is up to date");
                        return;
                    }
                    new AlertDialog.Builder(app).setTitle("Update AETHER?")
                        .setMessage("Download build "+code+" from "+source+"? Android will ask before installing.")
                        .setNegativeButton("Later",null)
                        .setPositiveButton("Download",(d,i)->download(source,code,digest)).show();
                });
            }catch(Exception e){
                finish(source,()->{
                    if(manual)app.toast("Check connection, repository and android-current release");
                    prefs.edit().putLong("nextCheck",System.currentTimeMillis()+RETRY).apply();
                });
            }
        });
    }
    private void download(String source,int code,String digest){
        busy=true;
        app.toast("Downloading update…");
        WORK.execute(()->{
            File tmp=new File(app.getCacheDir(),"incoming.apk");
            try{
                MessageDigest sha=MessageDigest.getInstance("SHA-256");
                try(OutputStream out=new java.security.DigestOutputStream(new FileOutputStream(tmp),sha)){
                    fetch("https://github.com/"+source+"/releases/download/android-current/AETHER-"+code+".apk",out,LIMIT);
                }
                StringBuilder actual=new StringBuilder("sha256:");
                for(byte b:sha.digest())actual.append(String.format(Locale.ROOT,"%02x",b&255));
                if(!digest.equals(actual.toString()))throw new IOException();
                PackageInfo apk=app.getPackageManager().getPackageArchiveInfo(tmp.getPath(),PackageManager.GET_SIGNING_CERTIFICATES);
                if(apk==null||!installed.packageName.equals(apk.packageName)||
                    apk.getLongVersionCode()!=code||code<=installed.getLongVersionCode()||
                    !Arrays.equals(installed.signingInfo.getApkContentsSigners(),apk.signingInfo.getApkContentsSigners())||
                    !tmp.renameTo(UpdateFile.file(app)))throw new IOException();
                finish(source,this::install);
            }catch(Exception e){
                finish(source,()->app.toast("Update download or signature verification failed"));
            }finally{tmp.delete();}
        });
    }
    private void install(){
        try{
            if(!app.getPackageManager().canRequestPackageInstalls()){
                pending=true;
                app.startActivity(new Intent(Settings.ACTION_MANAGE_UNKNOWN_APP_SOURCES,
                    Uri.parse("package:"+app.getPackageName())));
                return;
            }
            app.startActivity(new Intent(Intent.ACTION_VIEW)
                .setDataAndType(UpdateFile.URI,"application/vnd.android.package-archive")
                .addFlags(Intent.FLAG_GRANT_READ_URI_PERMISSION));
        }catch(RuntimeException e){pending=false;app.toast("Could not start Android installer");}
    }
}

// SPDX-FileCopyrightText: 2026 AETHER contributors
// SPDX-License-Identifier: Apache-2.0
package org.aether.browser;

import android.app.*;
import android.content.*;
import android.graphics.drawable.*;
import android.net.Uri;
import android.os.*;
import android.util.Patterns;
import android.view.*;
import android.view.inputmethod.*;
import android.webkit.*;
import android.widget.*;
import java.util.*;
import org.json.JSONArray;

public class Browser extends Activity {
    static final int BG=0xff100f19, PANEL=0xff242133, TEXT=0xfff4f0ff, LILAC=0xffc1adff;
    SharedPreferences prefs;
    Updates updates;
    FrameLayout content;
    LinearLayout root;
    TextView address, counter;
    ImageButton shield;
    ProgressBar progress;
    volatile boolean block;
    final ArrayList<String> tabs=new ArrayList<>();
    int index;
    WebView web;

    int dp(int n) { return Math.round(n*getResources().getDisplayMetrics().density); }
    LinearLayout row(boolean vertical) {
        LinearLayout l=new LinearLayout(this);
        l.setOrientation(vertical?1:0);
        l.setGravity(Gravity.CENTER);
        return l;
    }
    void flex(LinearLayout parent, View v, boolean vertical) {
        parent.addView(v,new LinearLayout.LayoutParams(vertical?-1:0,vertical?0:dp(48),1));
    }
    void pill(View v) {
        GradientDrawable d=new GradientDrawable();
        d.setCornerRadius(dp(18));
        d.setColor(PANEL);
        v.setBackground(d);
    }
    TextView label(String s,int size,int color) {
        TextView v=new TextView(this);
        v.setText(s);
        v.setTextColor(color);
        v.setTextSize(size);
        v.setGravity(Gravity.CENTER);
        return v;
    }
    ImageButton icon(int id,String desc,Runnable action) {
        ImageButton b=new ImageButton(this);
        b.setImageResource(id);
        b.setContentDescription(desc);
        b.setBackground(new RippleDrawable(android.content.res.ColorStateList.valueOf(0x44c1adff),null,new ColorDrawable(TEXT)));
        b.setOnClickListener(v->action.run());
        b.setMinimumWidth(dp(48));
        b.setMinimumHeight(dp(48));
        return b;
    }
    @Override public void onCreate(Bundle state) {
        super.onCreate(state);
        prefs=getSharedPreferences("browser",MODE_PRIVATE);
        block=prefs.getBoolean("shield",true);
        root=row(true);
        if(Build.VERSION.SDK_INT>=30) {
            getWindow().setDecorFitsSystemWindows(false);
            root.setOnApplyWindowInsetsListener((v,w)->{
                android.graphics.Insets i=w.getInsets(WindowInsets.Type.systemBars()|
                    WindowInsets.Type.displayCutout()|WindowInsets.Type.ime());
                v.setPadding(i.left,i.top,i.right,i.bottom);
                return w;
            });
        }
        content=new FrameLayout(this);
        flex(root,content,true);
        progress=new ProgressBar(this,null,android.R.attr.progressBarStyleHorizontal);
        root.addView(progress,-1,dp(4));
        LinearLayout bar=row(false);
        shield=icon(0,"Shield",this::shieldMenu);
        bar.addView(shield);
        address=label("",15,TEXT);
        address.setGravity(Gravity.START|Gravity.CENTER_VERTICAL);
        address.setSingleLine();
        address.setPadding(dp(16),0,dp(12),0);
        address.setOnClickListener(v->edit());
        pill(address);
        flex(bar,address,false);
        bar.addView(icon(R.drawable.rotate_cw,"Reload",()->{if(web!=null)web.reload();}));
        root.addView(bar,-1,dp(52));
        LinearLayout nav=row(false);
        flex(nav,icon(R.drawable.arrow_left,"Back",this::back),false);
        flex(nav,icon(R.drawable.arrow_right,"Forward",()->{if(web!=null)web.goForward();}),false);
        flex(nav,icon(R.drawable.plus,"New tab",()->add("")),false);
        counter=label("",17,LILAC);
        counter.setOnClickListener(v->switcher());
        flex(nav,counter,false);
        flex(nav,icon(R.drawable.ellipsis,"Menu",this::menu),false);
        root.addView(nav,-1,dp(52));
        setContentView(root);
        if(Build.VERSION.SDK_INT>=33)getOnBackInvokedDispatcher().registerOnBackInvokedCallback(0,this::back);
        updates=new Updates(this);
        tabs.addAll(read("tabs"));
        index=Math.max(0,Math.min(prefs.getInt("index",0),tabs.size()-1));
        Uri link=getIntent().getData();
        if(state==null && link!=null && http(link))add(link.toString());
        else if(tabs.isEmpty())add("");
        else showTab();
    }
    static boolean http(Uri u) {
        return ("https".equals(u.getScheme())||"http".equals(u.getScheme())) && u.getHost()!=null;
    }
    ArrayList<String> read(String key) {
        ArrayList<String> list=new ArrayList<>();
        try {
            JSONArray a=new JSONArray(prefs.getString(key,"[]"));
            for(int i=0;i<a.length();i++)list.add(a.getString(i));
        } catch(org.json.JSONException ignored) {}
        return list;
    }
    void save(String key,List<String> values) {
        prefs.edit().putString(key,new JSONArray(values).toString()).apply();
    }
    void remember(String key,String url) {
        ArrayList<String> list=read(key);
        list.remove(url);
        list.add(0,url);
        if(key.equals("history") && list.size()>200)list.remove(200);
        save(key,list);
    }
    void refresh() {
        save("tabs",tabs);
        prefs.edit().putInt("index",index).apply();
        String url=tabs.get(index);
        address.setText(url.isEmpty()?"Search or enter address":url);
        counter.setText("["+tabs.size()+"]");
        counter.setContentDescription("Tabs, "+tabs.size()+" open");
        shield.setImageResource(block?R.drawable.shield_check:R.drawable.shield_off);
    }
    void add(String url) {
        index=tabs.size();
        tabs.add(url);
        showTab();
    }
    void dispose() {
        content.removeAllViews();
        if(web!=null) {
            WebView old=web;
            web=null;
            old.destroy();
        }
    }
    void showTab() {
        dispose();
        refresh();
        progress.setVisibility(View.INVISIBLE);
        String url=tabs.get(index);
        if(!url.isEmpty()) { browse(url); return; }
        ScrollView scroll=new ScrollView(this);
        scroll.setFillViewport(true);
        LinearLayout home=row(true);
        GradientDrawable sky=new GradientDrawable(GradientDrawable.Orientation.TL_BR,
            new int[]{0xff312453,0xff161425,BG});
        scroll.setBackground(sky);
        home.setPadding(dp(24),dp(20),dp(24),dp(20));
        ImageView logo=new ImageView(this);
        logo.setImageResource(R.drawable.aether);
        home.addView(logo,dp(84),dp(84));
        TextView title=label("AETHER",32,TEXT);
        title.setLetterSpacing(.18f);
        home.addView(title,-1,dp(68));
        TextView search=label("Search DuckDuckGo",16,LILAC);
        search.setCompoundDrawablesWithIntrinsicBounds(R.drawable.search,0,0,0);
        search.setPadding(dp(16),0,dp(24),0);
        pill(search);
        search.setOnClickListener(v->edit());
        home.addView(search,-1,dp(56));
        LinearLayout links=row(false);
        for(String name:new String[]{"Bookmarks","History"}) {
            TextView link=label(name,15,TEXT);
            link.setOnClickListener(v->library(name));
            flex(links,link,false);
        }
        home.addView(links,-1,dp(80));
        scroll.addView(home);
        content.addView(scroll);
    }
    void edit() {
        EditText input=new EditText(this);
        input.setSingleLine();
        input.setHint("Search or enter address");
        input.setInputType(android.text.InputType.TYPE_CLASS_TEXT | android.text.InputType.TYPE_TEXT_VARIATION_URI);
        input.setText(tabs.get(index));
        input.selectAll();
        input.setImeOptions(EditorInfo.IME_ACTION_GO);
        AlertDialog dialog=new AlertDialog.Builder(this).setView(input)
            .setPositiveButton("Go",(d,i)->navigate(input.getText().toString()))
            .setNegativeButton("Cancel",null).create();
        input.setOnEditorActionListener((v,i,e)->{
            dialog.dismiss();
            navigate(v.getText().toString());
            return true;
        });
        dialog.getWindow().setSoftInputMode(WindowManager.LayoutParams.SOFT_INPUT_STATE_ALWAYS_VISIBLE);
        dialog.show();
        input.requestFocus();
    }
    void navigate(String text) {
        String s=text.trim();
        if(s.isEmpty())return;
        String url=http(Uri.parse(s))?s:Patterns.WEB_URL.matcher(s).matches() && !s.contains("://")
            ?"https://"+s:Queries.search(s);
        if(web==null)browse(url);
        else web.loadUrl(url);
    }
    void browse(String url) {
        if(!http(Uri.parse(url)))return;
        content.removeAllViews();
        web=new WebView(this);
        WebSettings settings=web.getSettings();
        settings.setJavaScriptEnabled(prefs.getBoolean("js",true));
        settings.setDomStorageEnabled(true);
        settings.setAllowFileAccess(false);
        settings.setAllowContentAccess(false);
        settings.setMixedContentMode(WebSettings.MIXED_CONTENT_NEVER_ALLOW);
        settings.setUseWideViewPort(true);
        settings.setLoadWithOverviewMode(true);
        settings.setBuiltInZoomControls(true);
        settings.setDisplayZoomControls(false);
        CookieManager.getInstance().setAcceptThirdPartyCookies(web,false);
        web.setWebViewClient(new WebViewClient(){
            @Override public boolean shouldOverrideUrlLoading(WebView v,WebResourceRequest r){
                return !http(r.getUrl());
            }
            @Override public WebResourceResponse shouldInterceptRequest(WebView v,WebResourceRequest r){
                if(block && !r.isForMainFrame() && Queries.blocked(r.getUrl().getHost()))
                    return new WebResourceResponse("text/plain","UTF-8",null);
                return null;
            }
            @Override public void doUpdateVisitedHistory(WebView v,String url,boolean reload){
                if(v!=web || !http(Uri.parse(url)))return;
                tabs.set(index,url);
                remember("history",url);
                refresh();
            }
            @Override public void onPageStarted(WebView v,String url,android.graphics.Bitmap favicon){
                if(v==web)address.setText(url);
            }
        });
        web.setWebChromeClient(new WebChromeClient(){
            @Override public void onProgressChanged(WebView v,int value){
                if(v!=web)return;
                progress.setProgress(value);
                progress.setVisibility(value==100?View.INVISIBLE:View.VISIBLE);
            }
        });
        web.setDownloadListener((link,ua,disposition,mime,size)->{
            if(!http(Uri.parse(link))) {toast("Unsupported download");return;}
            String name=URLUtil.guessFileName(link,disposition,mime);
            new AlertDialog.Builder(this).setTitle("Download file?").setMessage(name)
                .setNegativeButton("Cancel",null).setPositiveButton("Download",(d,i)->{
                    try {
                        DownloadManager.Request request=new DownloadManager.Request(Uri.parse(link))
                            .setTitle(name).setNotificationVisibility(DownloadManager.Request.VISIBILITY_VISIBLE_NOTIFY_COMPLETED);
                        if(Build.VERSION.SDK_INT>=29)request.setDestinationInExternalPublicDir(Environment.DIRECTORY_DOWNLOADS,name);
                        getSystemService(DownloadManager.class).enqueue(request);
                    } catch(RuntimeException e){toast("Download failed");}
                }).show();
        });
        content.addView(web);
        web.loadUrl(url);
    }
    void back(){
        if(web!=null && web.canGoBack())web.goBack();
        else if(web!=null){tabs.set(index,"");showTab();}
        else moveTaskToBack(true);
    }
    @Override public void onBackPressed(){back();}
    @Override protected void onResume(){
        super.onResume();
        if(web!=null)web.onResume();
        updates.resume();
    }
    @Override protected void onPause(){
        updates.pause();
        if(web!=null)web.onPause();
        super.onPause();
    }
    @Override protected void onDestroy(){dispose();super.onDestroy();}
    void toast(String message){Toast.makeText(this,message,Toast.LENGTH_SHORT).show();}
    void switcher(){
        String[] items=tabs.toArray(new String[0]);
        for(int i=0;i<items.length;i++)items[i]=(i==index?"●  ":"")+(items[i].isEmpty()?"New tab":items[i]);
        new AlertDialog.Builder(this).setTitle("Tabs").setItems(items,(d,i)->{
            if(index!=i){index=i;showTab();}
        }).setPositiveButton("New tab",(d,i)->add("")).setNegativeButton("Close current",(d,i)->{
            tabs.remove(index);
            if(tabs.isEmpty())tabs.add("");
            index=Math.min(index,tabs.size()-1);
            showTab();
        }).show();
    }
    void library(String name){
        String key=name.toLowerCase(Locale.ROOT);
        ArrayList<String> items=read(key);
        AlertDialog.Builder b=new AlertDialog.Builder(this).setTitle(name);
        if(items.isEmpty())b.setMessage("Nothing here yet");
        else b.setItems(items.toArray(new String[0]),(d,i)->navigate(items.get(i)));
        b.setNegativeButton("Done",null);
        if(key.equals("history"))b.setNeutralButton("Clear history",(d,i)->{
            prefs.edit().remove(key).apply();
            if(web!=null)web.clearHistory();
        });
        b.show();
    }
    void shieldMenu(){
        boolean js=prefs.getBoolean("js",true);
        new AlertDialog.Builder(this).setTitle("AETHER Shield")
            .setMultiChoiceItems(new String[]{"Block known tracker domains","Allow JavaScript"},
            new boolean[]{block,js},(d,i,on)->{
                if(i==0)block=on;
                prefs.edit().putBoolean(i==0?"shield":"js",on).apply();
                refresh();
                if(web!=null){web.getSettings().setJavaScriptEnabled(prefs.getBoolean("js",true));web.reload();}
            }).setPositiveButton("Done",null).show();
    }
    void menu(){
        String url=tabs.get(index);
        ArrayList<String> bookmarks=read("bookmarks");
        boolean saved=bookmarks.contains(url);
        String[] items={"Bookmarks","History","App updates",saved?"Remove bookmark":"Bookmark page","Share link","Find in page","Home"};
        new AlertDialog.Builder(this).setItems(Arrays.copyOf(items,url.isEmpty()?3:items.length),(d,i)->{
            switch(i){
                case 0: case 1: library(items[i]);break;
                case 2: updates.settings();break;
                case 3:
                    if(saved){bookmarks.remove(url);save("bookmarks",bookmarks);}
                    else remember("bookmarks",url);
                    toast(saved?"Bookmark removed":"Bookmark added");break;
                case 4: startActivity(Intent.createChooser(new Intent(Intent.ACTION_SEND)
                    .setType("text/plain").putExtra(Intent.EXTRA_TEXT,url),"Share link"));break;
                case 5:
                    EditText term=new EditText(this);
                    new AlertDialog.Builder(this).setTitle("Find in page").setView(term)
                        .setPositiveButton("Find",(a,n)->web.findAllAsync(term.getText().toString()))
                        .setNegativeButton("Clear",(a,n)->web.clearMatches()).show();break;
                case 6: tabs.set(index,"");showTab();
            }
        }).show();
    }
}

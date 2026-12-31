// SPDX-FileCopyrightText: 2026 AETHER contributors
// SPDX-License-Identifier: Apache-2.0
package org.aether.browser;

import java.net.URLEncoder;
import java.util.*;
import java.util.regex.*;

final class Queries {
    private static final Map<String,String> engines=new HashMap<>();
    static {
        String[] entries={
        "!d","https://duckduckgo.com/?q=", "!g","https://www.google.com/search?q=",
        "!b","https://search.brave.com/search?q=", "!s","https://www.startpage.com/search?query=",
        "!w","https://en.wikipedia.org/w/index.php?search=", "!aw","https://wiki.archlinux.org/index.php?search=",
        "!gh","https://github.com/search?q="};
        for(int i=0;i<entries.length;i+=2)engines.put(entries[i],entries[i+1]);
    }
    static String search(String text) {
        int space=text.indexOf(' ');
        String engine=space>0?engines.get(text.substring(0,space)):null;
        String term=engine==null?text:text.substring(space+1);
        try {
            return (engine==null?engines.get("!d"):engine)+URLEncoder.encode(term,"UTF-8");
        } catch(java.io.UnsupportedEncodingException impossible){throw new AssertionError(impossible);}
    }
    static boolean blocked(String host) {
        if(host==null)return false;
        host=host.toLowerCase(Locale.ROOT);
        for(String domain:TRACKERS)
            if(host.equals(domain)||host.endsWith("."+domain))return true;
        return false;
    }
    private static final String[] TRACKERS={"doubleclick.net","googlesyndication.com",
        "googleadservices.com","google-analytics.com","facebook.net","hotjar.com",
        "scorecardresearch.com","adsrvr.org","criteo.com","taboola.com","outbrain.com"};
    static boolean repository(String repo) {
        return repo.matches("[A-Za-z0-9-]{1,39}/[A-Za-z0-9_.-]{1,100}") && !repo.endsWith("/.") && !repo.endsWith("/..");
    }
    static int version(String name) {
        Matcher m=Pattern.compile("AETHER-([1-9][0-9]{0,8})\\.apk").matcher(name);
        return m.matches()?Integer.parseInt(m.group(1)):0;
    }
}

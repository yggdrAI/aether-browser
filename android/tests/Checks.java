// SPDX-FileCopyrightText: 2026 AETHER contributors
// SPDX-License-Identifier: Apache-2.0
package org.aether.browser;

public class Checks {
    public static void main(String[] args) {
        assert Queries.search("!w black holes").equals("https://en.wikipedia.org/w/index.php?search=black+holes");
        assert Queries.search("a & b").equals("https://duckduckgo.com/?q=a+%26+b");
        assert Queries.blocked("Ads.Doubleclick.net");
        assert !Queries.blocked("notdoubleclick.net");
        assert !Queries.blocked("doubleclick.net.example.org");
        assert Queries.repository("user/project-name");
        assert !Queries.repository("user/..");
        assert !Queries.repository("https://github.com/user/project");
        assert Queries.version("AETHER-102.apk")==102;
        assert Queries.version("AETHER-0.apk")==0;
        assert Queries.version("AETHER-4xapk")==0;
        assert Queries.version("AETHER-999999999999.apk")==0;
    }
}

// SPDX-FileCopyrightText: 2026 AETHER contributors
// SPDX-License-Identifier: Apache-2.0

// Time per request in the filter engines:  filter_bench [--requests FILE] LIST.txt...
// FILE has lines of "address type page".
#include "privacy/FilterEngine.h"

#include <QElapsedTimer>
#include <QFile>
#include <cstdio>

int main(int argc, char **argv)
{
    QByteArray list;
    QList<QByteArrayList> recorded;
    if (argc > 2 && qstrcmp(argv[1], "--requests") == 0) {
        QFile f(QString::fromLocal8Bit(argv[2]));
        if (f.open(QIODevice::ReadOnly))
            for (const QByteArray &line : f.readAll().split('\n'))
                if (const auto parts = line.split(' '); parts.size() == 3)
                    recorded.append(parts);
        argc -= 2;
        argv += 2;
    }
    for (int i = 1; i < argc; ++i)
        if (QFile f(QString::fromLocal8Bit(argv[i])); f.open(QIODevice::ReadOnly))
            list += f.readAll() + '\n';
    QElapsedTimer t;
    t.start();
    const auto fresh = FilterEngine::compile({}, {}, list);
    const qint64 compiled = t.restart();
    const QByteArray stored = fresh->serialize();
    t.restart();
    const auto engine = FilterEngine::load(stored);
    std::printf("compile %lld ms, load from cache %lld ms, %lld KB\n", (long long)compiled, (long long)t.elapsed(), (long long)stored.size() / 1024);
    if (recorded.isEmpty())
        recorded = {{"https://www.google-analytics.com/analytics.js", "script", "https://www.bbc.com/news"},
                    {"https://static.files.bbci.co.uk/core/bundle-service.f1e4.js", "script", "https://www.bbc.com/news"},
                    {"https://ichef.bbci.co.uk/news/480/cpsprodpb/a1b2/live/c0.jpg.webp", "image", "https://www.bbc.com/news"},
                    {"https://www.bbc.com/api/v1/content/block?page=1&size=20", "xhr", "https://www.bbc.com/news"}};
    for (int round = 0; round < 3; ++round) {
        int n = 0, blocked = 0;
        t.restart();
        for (int i = 0; i < (round ? 20 : 1); ++i)
            for (const auto &r : std::as_const(recorded)) {
                ++n;
                blocked += engine->check(r[0], r[2], r[1], "GET") & FilterEngine::Block;
            }
        std::printf("round %d: %.1f us per request, %d of %d blocked\n", round, t.nsecsElapsed() / 1000.0 / n, blocked, n);
    }
}

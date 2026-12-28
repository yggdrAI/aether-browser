// SPDX-FileCopyrightText: 2026 AETHER contributors
// SPDX-License-Identifier: Apache-2.0

#include "performance/ResourceMonitor.h"
#include "performance/SuspensionPolicy.h"
#include "storage/Database.h"
#include "storage/Settings.h"

#include <QSignalSpy>
#include "platform/Graphics.h"
#include <QDir>
#include <QTemporaryDir>
#include <QTest>

using namespace Qt::StringLiterals;

class TestPerformance : public QObject
{
    Q_OBJECT
private Q_SLOTS:
    void nvidiaStaysAsleepOnlyWithoutScreen()
    {
        QTemporaryDir dir;
        const QDir d(dir.path());
        const auto card = [&](const QString &name, const QString &driver, const QString &port, const QByteArray &status) {
            d.mkpath(u"drivers/"_s + driver);
            d.mkpath(name + u"/device");
            d.mkpath(name + u'-' + port);
            QFile::remove(d.filePath(name + u"/device/driver"));
            QVERIFY(QFile::link(d.filePath(u"drivers/"_s + driver), d.filePath(name + u"/device/driver")));
            QFile f(d.filePath(name + u'-' + port + u"/status"));
            QVERIFY(f.open(QIODevice::WriteOnly));
            f.write(status + '\n');
        };
        card(u"card1"_s, u"amdgpu"_s, u"eDP-1"_s, "connected");
        QVERIFY(!Graphics::nvidiaIsIdle(dir.path())); // there is none
        card(u"card0"_s, u"nvidia"_s, u"HDMI-A-1"_s, "disconnected");
        QVERIFY(Graphics::nvidiaIsIdle(dir.path()));
        card(u"card0"_s, u"nvidia"_s, u"HDMI-A-1"_s, "connected");
        QVERIFY(!Graphics::nvidiaIsIdle(dir.path()));
        card(u"card0"_s, u"nvidia"_s, u"HDMI-A-1"_s, "disconnected");
        card(u"card1"_s, u"amdgpu"_s, u"eDP-1"_s, "disconnected");
        QVERIFY(!Graphics::nvidiaIsIdle(dir.path())); // unknown: change nothing
    }

    void suspension()
    {
        Database db(u":memory:"_s);
        Settings s(&db);
        SuspensionPolicy p(&s);
        using P = SuspensionPolicy;
        QCOMPARE(p.decide({.idleMinutes = 1}), P::Active);
        QCOMPARE(p.decide({.idleMinutes = 6}), P::Frozen);
        QCOMPARE(p.decide({.idleMinutes = 31}), P::Discarded);
        const P::Tab awake[] = {
            {.idleMinutes = 999, .visible = true}, {.idleMinutes = 999, .loading = true},
            {.idleMinutes = 999, .audible = true}, {.idleMinutes = 999, .downloading = true},
            {.idleMinutes = 999, .isProtected = true}, {.idleMinutes = 999, .busy = true},
            {.idleMinutes = 999, .unsavedInput = true}};
        for (const P::Tab &t : awake) {
            QString why;
            QCOMPARE(p.decide(t, &why), P::Active);
            QVERIFY(!why.isEmpty());
        }
        // By hand it works at once, but never against a reason to stay awake.
        QCOMPARE(p.evaluate({{u"idleMinutes"_s, 0}}, true)[u"state"_s].toInt(), int(P::Discarded));
        QCOMPARE(p.evaluate({{u"audible"_s, true}}, true)[u"state"_s].toInt(), int(P::Active));
        s.set(u"suspendEnabled"_s, false);
        QCOMPARE(p.decide({.idleMinutes = 999}), P::Active);
    }

    void readsGraphicsDrivers()
    {
        // amdgpu, i915 and nouveau name things differently.
        QHash<QByteArray, quint64> engines;
        double memory = 0;
        ResourceMonitor::readGpuClient("pos:\t0\ndrm-driver:\tamdgpu\ndrm-client-id:\t41\ndrm-engine-gfx:\t5000 ns\ndrm-engine-compute:\t70 ns\ndrm-memory-vram:\t2048 KiB\ndrm-memory-gtt: \t1024 KiB\n", &engines, &memory);
        QCOMPARE(engines.value("gfx"), 5000);
        QCOMPARE(memory, 3072 * 1024.0);
        ResourceMonitor::readGpuClient("drm-engine-render:\t9 ns\ndrm-engine-capacity-video:\t2\ndrm-resident-system0:\t1 MiB\n", &engines, &memory);
        QCOMPARE(engines.size(), 3);
        QCOMPARE(memory, 4096 * 1024.0);
        ResourceMonitor::readGpuClient("flags: 02\n", &engines, &memory);
        QCOMPARE(engines.size(), 3);
    }

    void measuresThisProcess()
    {
        ResourceMonitor m;
        QSignalSpy spy(&m, &ResourceMonitor::updated);
        m.watch(100);
        QVERIFY(spy.wait(3000));
        QElapsedTimer t;
        t.start();
        volatile double x = 1;
        while (t.elapsed() < 400)
            x = x * 1.0000001;
        m.sample();
        QVERIFY(m.memory() > 1e6 && m.memory() < m.systemMemory());
        QVERIFY(m.cpu() > 0 && m.cpu() <= 101);
        QVERIFY(m.forPid(QCoreApplication::applicationPid()).contains(u"memory"_s));
        m.unwatch(100);
        spy.clear();
        QTest::qWait(300);
        QCOMPARE(spy.count(), 0); // costs nothing when nobody looks
    }

    void processKinds()
    {
        QCOMPARE(ResourceMonitor::kindFromCommandLine(QByteArray("x\0--type=renderer\0--a", 20)), u"page"_s);
        QCOMPARE(ResourceMonitor::kindFromCommandLine("/usr/lib/qt6/QtWebEngineProcess --type=renderer --lang=en"), u"page"_s);
        QCOMPARE(ResourceMonitor::kindFromCommandLine("/x/QtWebEngineProcess --type=utility --utility-sub-type=network.mojom.NetworkService"), u"network"_s);
        QCOMPARE(ResourceMonitor::kindFromCommandLine("aether"), u"browser"_s);
    }
};

QTEST_GUILESS_MAIN(TestPerformance)
#include "tst_performance.moc"

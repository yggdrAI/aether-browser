// SPDX-FileCopyrightText: 2026 AETHER contributors
// SPDX-License-Identifier: Apache-2.0

#include "ResourceMonitor.h"

#include <QCoreApplication>
#include <QDir>
#include <QFile>
#include <QThread>

#include <unistd.h>

using namespace Qt::StringLiterals;

namespace {
constexpr int kTrail = 60;

QByteArray slurp(const QString &path)
{
    QFile f(path);
    return f.open(QIODevice::ReadOnly) ? f.readAll() : QByteArray();
}

double kilobytes(const QByteArray &text, const char *field)
{
    const qsizetype at = text.indexOf(field);
    if (at < 0)
        return 0;
    const qsizetype start = at + qsizetype(qstrlen(field));
    return text.sliced(start, text.indexOf("kB", start) - start).trimmed().toDouble() * 1024;
}
}

ResourceMonitor::ResourceMonitor(QObject *parent) : QObject(parent)
{
    connect(&m_timer, &QTimer::timeout, this, &ResourceMonitor::sample);
}

double ResourceMonitor::systemMemory() const
{
    static const double total = kilobytes(slurp(u"/proc/meminfo"_s), "MemTotal:");
    return total;
}

void ResourceMonitor::watch(int intervalMs)
{
    m_watchers.insert(intervalMs, 1);
    applyInterval();
}

void ResourceMonitor::unwatch(int intervalMs)
{
    if (const auto it = m_watchers.find(intervalMs); it != m_watchers.end())
        m_watchers.erase(it);
    applyInterval();
}

void ResourceMonitor::applyInterval()
{
    if (m_watchers.isEmpty()) {
        m_timer.stop();
        return;
    }
    const int wanted = m_watchers.firstKey();
    if (!m_timer.isActive()) {
        m_timer.start(wanted);
        QTimer::singleShot(0, this, &ResourceMonitor::sample);
    } else if (m_timer.interval() != wanted) {
        m_timer.setInterval(wanted);
    }
}

QString ResourceMonitor::kindFromCommandLine(const QByteArray &cmdline)
{
    // Chromium joins the arguments of its processes with spaces.
    const auto args = QByteArray(cmdline).replace(' ', '\0').split('\0');
    for (const QByteArray &a : args) // follows the more general --type
        if (a.startsWith("--utility-sub-type="))
            return a.contains("network") ? u"network"_s : a.contains("audio") ? u"audio"_s : u"service"_s;
    for (const QByteArray &a : args) {
        if (a == "--type=renderer")
            return u"page"_s;
        if (a == "--type=gpu-process")
            return u"graphics"_s;
        if (a == "--type=zygote")
            return u"launcher"_s;
        if (a.startsWith("--type="))
            return u"service"_s;
    }
    return u"browser"_s;
}

bool ResourceMonitor::readStat(qint64 pid, Process *out)
{
    const QByteArray stat = slurp(u"/proc/%1/stat"_s.arg(pid));
    // The name in parentheses may itself contain spaces and parentheses.
    const qsizetype end = stat.lastIndexOf(')');
    if (end < 0)
        return false;
    const auto f = stat.sliced(end + 2).split(' ');
    if (f.size() < 13)
        return false;
    out->pid = pid;
    out->parent = f[1].toLongLong();
    out->ticks = f[11].toULongLong() + f[12].toULongLong();
    return true;
}

void ResourceMonitor::sample()
{
    QHash<qint64, Process> all;
    for (const QString &name : QDir(u"/proc"_s).entryList(QDir::Dirs)) {
        bool ok = false;
        const qint64 pid = name.toLongLong(&ok);
        Process p;
        if (ok && readStat(pid, &p))
            all.insert(pid, p);
    }
    const qint64 self = QCoreApplication::applicationPid();
    const auto ours = [&](qint64 pid) {
        for (int depth = 0; pid > 1 && depth < 16; ++depth) {
            if (pid == self)
                return true;
            pid = all.value(pid).parent;
        }
        return false;
    };

    const double seconds = m_clock.isValid() ? m_clock.nsecsElapsed() / 1e9 : 0;
    m_clock.start();
    const double tick = double(sysconf(_SC_CLK_TCK)) * QThread::idealThreadCount();
    QHash<qint64, quint64> ticks;
    m_processes.clear();
    m_memory = m_cpu = 0;
    m_exact = true;
    for (Process p : std::as_const(all)) {
        if (!ours(p.pid))
            continue;
        p.kind = p.pid == self ? u"browser"_s : kindFromCommandLine(slurp(u"/proc/%1/cmdline"_s.arg(p.pid)));
        // Proportional memory counts shared pages once; sandboxed processes may
        // not reveal it, then resident minus shared-file memory has to do.
        p.memory = kilobytes(slurp(u"/proc/%1/smaps_rollup"_s.arg(p.pid)), "\nPss:");
        if (p.memory == 0) {
            const auto statm = slurp(u"/proc/%1/statm"_s.arg(p.pid)).split(' ');
            if (statm.size() > 2)
                p.memory = (statm[1].toDouble() - statm[2].toDouble()) * double(sysconf(_SC_PAGESIZE));
            p.exact = m_exact = false;
        }
        ticks[p.pid] = p.ticks;
        if (seconds > 0 && m_lastTicks.contains(p.pid))
            p.cpu = double(p.ticks - m_lastTicks[p.pid]) / tick / seconds * 100;
        m_memory += p.memory;
        m_cpu += p.cpu;
        m_processes.append(p);
    }
    m_lastTicks = ticks;
    std::sort(m_processes.begin(), m_processes.end(),
              [](const Process &a, const Process &b) { return a.memory > b.memory; });
    m_available = kilobytes(slurp(u"/proc/meminfo"_s), "MemAvailable:");
    const auto push = [](QVariantList &trail, double v) {
        trail.append(v);
        if (trail.size() > kTrail)
            trail.removeFirst();
    };
    push(m_memoryTrail, m_memory);
    push(m_cpuTrail, m_cpu);
    Q_EMIT updated();
}

QVariantList ResourceMonitor::processes() const
{
    QVariantList out;
    for (const Process &p : m_processes)
        out.append(QVariantMap{{u"pid"_s, p.pid}, {u"kind"_s, p.kind}, {u"memory"_s, p.memory}, {u"cpu"_s, p.cpu}});
    return out;
}

QVariantMap ResourceMonitor::forPid(qint64 pid) const
{
    for (const Process &p : m_processes)
        if (p.pid == pid)
            return {{u"memory"_s, p.memory}, {u"cpu"_s, p.cpu}};
    return {};
}

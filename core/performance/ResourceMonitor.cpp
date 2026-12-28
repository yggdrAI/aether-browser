// SPDX-FileCopyrightText: 2026 AETHER contributors
// SPDX-License-Identifier: Apache-2.0

#include "ResourceMonitor.h"

#include <QCoreApplication>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QSet>
#include <QThread>

#if defined(Q_OS_LINUX)
#include <unistd.h>
#elif defined(Q_OS_WIN)
#include <windows.h>
#include <psapi.h>
#include <tlhelp32.h>
#elif defined(Q_OS_MACOS)
#include <libproc.h>
#include <mach/mach.h>
#include <mach/mach_time.h>
#include <sys/sysctl.h>
#endif

using namespace Qt::StringLiterals;

namespace {
constexpr int kTrail = 150;

[[maybe_unused]] QByteArray slurp(const QString &path)
{
    QFile f(path);
    return f.open(QIODevice::ReadOnly) ? f.readAll() : QByteArray();
}

[[maybe_unused]] double kilobytes(const QByteArray &text, const char *field)
{
    const qsizetype at = text.indexOf(field);
    if (at < 0)
        return 0;
    const qsizetype start = at + qsizetype(qstrlen(field));
    return text.sliced(start, text.indexOf("kB", start) - start).trimmed().toDouble() * 1024;
}
}

// ---- what differs between systems --------------------------------------------
#if defined(Q_OS_LINUX)
double ResourceMonitor::systemMemory() const
{
    static const double total = kilobytes(slurp(u"/proc/meminfo"_s), "MemTotal:");
    return total;
}

static double freeMemory() { return kilobytes(slurp(u"/proc/meminfo"_s), "MemAvailable:"); }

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
    out->busy = double(f[11].toULongLong() + f[12].toULongLong()) / double(sysconf(_SC_CLK_TCK));
    return true;
}

QHash<qint64, ResourceMonitor::Process> ResourceMonitor::allProcesses()
{
    QHash<qint64, Process> all;
    for (const QString &name : QDir(u"/proc"_s).entryList(QDir::Dirs)) {
        bool ok = false;
        const qint64 pid = name.toLongLong(&ok);
        Process p;
        if (ok && readStat(pid, &p))
            all.insert(pid, p);
    }
    return all;
}

void ResourceMonitor::measure(Process *p)
{
    p->kind = kindFromCommandLine(slurp(u"/proc/%1/cmdline"_s.arg(p->pid)));
    // Proportional memory counts shared pages once; sandboxed processes may
    // not reveal it, then resident minus shared-file memory has to do.
    p->memory = kilobytes(slurp(u"/proc/%1/smaps_rollup"_s.arg(p->pid)), "\nPss:");
    if (p->memory == 0) {
        const auto statm = slurp(u"/proc/%1/statm"_s.arg(p->pid)).split(' ');
        if (statm.size() > 2)
            p->memory = (statm[1].toDouble() - statm[2].toDouble()) * double(sysconf(_SC_PAGESIZE));
        p->exact = false;
    }
}
#elif defined(Q_OS_WIN)
double ResourceMonitor::systemMemory() const
{
    MEMORYSTATUSEX s{.dwLength = sizeof s};
    return GlobalMemoryStatusEx(&s) ? double(s.ullTotalPhys) : 0;
}

static double freeMemory()
{
    MEMORYSTATUSEX s{.dwLength = sizeof s};
    return GlobalMemoryStatusEx(&s) ? double(s.ullAvailPhys) : 0;
}

bool ResourceMonitor::readStat(qint64, Process *) { return false; }

QHash<qint64, ResourceMonitor::Process> ResourceMonitor::allProcesses()
{
    QHash<qint64, Process> all;
    const HANDLE list = CreateToolhelp32Snapshot(TH32CS_SNAPPROCESS, 0);
    PROCESSENTRY32W e{};
    e.dwSize = sizeof e;
    for (BOOL more = Process32FirstW(list, &e); more; more = Process32NextW(list, &e)) {
        Process p;
        p.pid = e.th32ProcessID;
        p.parent = e.th32ParentProcessID;
        all.insert(p.pid, p);
    }
    CloseHandle(list);
    return all;
}

void ResourceMonitor::measure(Process *p)
{
    p->kind = u"service"_s; // the command line of others is not readable here
    const HANDLE h = OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION, FALSE, DWORD(p->pid));
    if (!h)
        return;
    PROCESS_MEMORY_COUNTERS_EX m{};
    if (K32GetProcessMemoryInfo(h, reinterpret_cast<PROCESS_MEMORY_COUNTERS *>(&m), sizeof m))
        p->memory = double(m.PrivateUsage);
    FILETIME made, ended, kernel, user;
    if (GetProcessTimes(h, &made, &ended, &kernel, &user)) {
        const auto s = [](FILETIME t) { return double((quint64(t.dwHighDateTime) << 32) | t.dwLowDateTime) / 1e7; };
        p->busy = s(kernel) + s(user);
    }
    CloseHandle(h);
}
#elif defined(Q_OS_MACOS)
double ResourceMonitor::systemMemory() const
{
    quint64 bytes = 0;
    size_t size = sizeof bytes;
    sysctlbyname("hw.memsize", &bytes, &size, nullptr, 0);
    return double(bytes);
}

static double freeMemory()
{
    vm_statistics64_data_t s;
    mach_msg_type_number_t n = HOST_VM_INFO64_COUNT;
    if (host_statistics64(mach_host_self(), HOST_VM_INFO64, reinterpret_cast<host_info64_t>(&s), &n) != KERN_SUCCESS)
        return 0;
    return double(s.free_count + s.inactive_count) * double(vm_page_size);
}

bool ResourceMonitor::readStat(qint64 pid, Process *out)
{
    proc_bsdinfo info;
    if (proc_pidinfo(int(pid), PROC_PIDTBSDINFO, 0, &info, sizeof info) != int(sizeof info))
        return false;
    out->pid = pid;
    out->parent = info.pbi_ppid;
    return true;
}

QHash<qint64, ResourceMonitor::Process> ResourceMonitor::allProcesses()
{
    QHash<qint64, Process> all;
    QList<pid_t> pids(proc_listallpids(nullptr, 0) + 64);
    pids.resize(qMax(0, proc_listallpids(pids.data(), int(pids.size() * sizeof(pid_t)))));
    for (const pid_t pid : std::as_const(pids))
        if (Process p; readStat(pid, &p))
            all.insert(pid, p);
    return all;
}

void ResourceMonitor::measure(Process *p)
{
    p->kind = u"service"_s;
    rusage_info_v2 r;
    if (proc_pid_rusage(int(p->pid), RUSAGE_INFO_V2, reinterpret_cast<rusage_info_t *>(&r)) == 0) {
        static const double unit = [] { mach_timebase_info_data_t t; mach_timebase_info(&t); return double(t.numer) / t.denom / 1e9; }();
        p->memory = double(r.ri_phys_footprint);
        p->busy = double(r.ri_user_time + r.ri_system_time) * unit;
    }
}
#endif

ResourceMonitor::ResourceMonitor(QObject *parent) : QObject(parent)
{
    connect(&m_timer, &QTimer::timeout, this, &ResourceMonitor::sample);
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

void ResourceMonitor::sample()
{
    const QHash<qint64, Process> all = allProcesses();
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
    QHash<qint64, double> busy;
    m_processes.clear();
    m_memory = m_cpu = 0;
    m_exact = true;
    for (Process p : std::as_const(all)) {
        if (!ours(p.pid))
            continue;
        measure(&p);
        if (p.pid == self)
            p.kind = u"browser"_s;
        m_exact = m_exact && p.exact;
        busy[p.pid] = p.busy;
        if (seconds > 0 && m_lastBusy.contains(p.pid))
            p.cpu = qMax(0.0, p.busy - m_lastBusy[p.pid]) / QThread::idealThreadCount() / seconds * 100;
        m_memory += p.memory;
        m_cpu += p.cpu;
        m_processes.append(p);
    }
    m_lastBusy = busy;
    // Looks at every open file of every process, so only while the performance page is open.
    if (!m_watchers.isEmpty() && m_watchers.firstKey() <= 2000)
        sampleGpu(seconds);
    else
        m_gpu = -1;
    std::sort(m_processes.begin(), m_processes.end(),
              [](const Process &a, const Process &b) { return a.memory > b.memory; });
    m_available = freeMemory();
    const auto push = [](QVariantList &trail, double v) {
        trail.append(v);
        if (trail.size() > kTrail)
            trail.removeFirst();
    };
    push(m_memoryTrail, m_memory);
    push(m_cpuTrail, m_cpu);
    if (m_gpu >= 0)
        push(m_gpuTrail, m_gpu);
    Q_EMIT updated();
}

void ResourceMonitor::readGpuClient(const QByteArray &info, QHash<QByteArray, quint64> *engines, double *memory)
{
    double vram = 0, gtt = 0;
    for (const QByteArray &line : info.split('\n')) {
        const qsizetype colon = line.indexOf(':');
        if (colon < 0 || !line.startsWith("drm-"))
            continue;
        const QByteArray name = line.first(colon);
        const auto value = line.sliced(colon + 1).trimmed().split(' ');
        const quint64 n = value.first().toULongLong(), unit = value.value(1) == "KiB" ? 1024 : value.value(1) == "MiB" ? 1048576 : 1;
        if (name.startsWith("drm-engine-") && !name.startsWith("drm-engine-capacity-"))
            (*engines)[name.sliced(11)] += n;
        else if (name == "drm-memory-vram" || name == "drm-resident-vram0" || name == "drm-resident-local0")
            vram = double(n * unit);
        else if (name == "drm-memory-gtt" || name == "drm-resident-system0" || name == "drm-resident-gtt")
            gtt = double(n * unit);
    }
    *memory += vram + gtt;
}

// Time the graphics engines spent on this browser. Chromium's graphics thread
// runs in the main process, so most of it is found there.
void ResourceMonitor::sampleGpu(double seconds)
{
#ifdef Q_OS_LINUX
    QHash<QByteArray, quint64> engines;
    QSet<QByteArray> clients;
    double memory = 0;
    for (const Process &p : std::as_const(m_processes)) {
        const QString dir = u"/proc/%1/fd/"_s.arg(p.pid);
        for (const QFileInfo &fd : QDir(dir).entryInfoList(QDir::Files | QDir::System)) {
            if (!fd.symLinkTarget().startsWith(u"/dev/dri/"))
                continue;
            const QByteArray info = slurp(u"/proc/%1/fdinfo/%2"_s.arg(p.pid).arg(fd.fileName()));
            const qsizetype at = info.indexOf("drm-client-id:"), pdev = info.indexOf("drm-pdev:");
            if (at < 0)
                continue;
            const QByteArray id = info.sliced(at, info.indexOf('\n', at) - at) + (pdev < 0 ? QByteArray() : info.sliced(pdev, info.indexOf('\n', pdev) - pdev));
            if (clients.contains(id)) // several descriptors, one client
                continue;
            clients.insert(id);
            readGpuClient(info, &engines, &memory);
        }
    }
    m_gpu = -1;
    if (!engines.isEmpty()) {
        m_gpu = 0;
        if (seconds > 0)
            for (auto it = engines.cbegin(); it != engines.cend(); ++it)
                if (m_lastEngines.contains(it.key()) && it.value() > m_lastEngines[it.key()])
                    m_gpu = qMax(m_gpu, qMin(100.0, double(it.value() - m_lastEngines[it.key()]) / 1e9 / seconds * 100));
    }
    m_lastEngines = engines;
    m_gpuMemory = memory;
#else
    Q_UNUSED(seconds)
#endif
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

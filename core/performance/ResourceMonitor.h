// SPDX-FileCopyrightText: 2026 AETHER contributors
// SPDX-License-Identifier: Apache-2.0

#pragma once

#include <QElapsedTimer>
#include <QHash>
#include <QObject>
#include <QTimer>
#include <QVariantList>

// Measures the browser's own process tree through /proc. It only runs while
// something on screen needs it (see `watchers`).
class ResourceMonitor : public QObject
{
    Q_OBJECT
    Q_PROPERTY(double memory READ memory NOTIFY updated)             // bytes, whole tree
    Q_PROPERTY(double cpu READ cpu NOTIFY updated)                   // percent of the whole machine
    Q_PROPERTY(double systemMemory READ systemMemory CONSTANT)       // bytes
    Q_PROPERTY(double systemAvailable READ systemAvailable NOTIFY updated)
    Q_PROPERTY(QVariantList processes READ processes NOTIFY updated) // {pid, kind, memory, cpu}
    Q_PROPERTY(QVariantList memoryTrail READ memoryTrail NOTIFY updated)
    Q_PROPERTY(QVariantList cpuTrail READ cpuTrail NOTIFY updated)
    Q_PROPERTY(double gpu READ gpu NOTIFY updated)                   // percent of its busiest engine; -1: not available
    Q_PROPERTY(double gpuMemory READ gpuMemory NOTIFY updated)
    Q_PROPERTY(QVariantList gpuTrail READ gpuTrail NOTIFY updated)
    Q_PROPERTY(bool exact READ exact NOTIFY updated)                 // false: shared memory is estimated
public:
    struct Process {
        qint64 pid = 0, parent = 0;
        double busy = 0; // seconds of processor time so far
        QString kind;
        double memory = 0, cpu = 0;
        bool exact = true;
    };

    explicit ResourceMonitor(QObject *parent = nullptr);
    double gpu() const { return m_gpu; }
    double gpuMemory() const { return m_gpuMemory; }
    QVariantList gpuTrail() const { return m_gpuTrail; }
    // What the kernel's DRM drivers write about one client: engine -> nanoseconds.
    static void readGpuClient(const QByteArray &info, QHash<QByteArray, quint64> *engines, double *memory);
    double memory() const { return m_memory; }
    double cpu() const { return m_cpu; }
    double systemMemory() const;
    double systemAvailable() const { return m_available; }
    QVariantList processes() const;
    QVariantList memoryTrail() const { return m_memoryTrail; }
    QVariantList cpuTrail() const { return m_cpuTrail; }
    bool exact() const { return m_exact; }

    Q_INVOKABLE void watch(int intervalMs); // balanced by unwatch()
    Q_INVOKABLE void unwatch(int intervalMs);
    Q_INVOKABLE QVariantMap forPid(qint64 pid) const;
    Q_INVOKABLE void sample();

    static bool readStat(qint64 pid, Process *out);
    static QString kindFromCommandLine(const QByteArray &cmdline);

Q_SIGNALS:
    void updated();

private:
    void applyInterval();
    QTimer m_timer;
    QElapsedTimer m_clock;
    QMultiMap<int, int> m_watchers;
    static QHash<qint64, Process> allProcesses();
    static void measure(Process *p);
    void sampleGpu(double seconds);
    QHash<qint64, double> m_lastBusy;
    QHash<QByteArray, quint64> m_lastEngines;
    QVariantList m_gpuTrail;
    double m_gpu = -1, m_gpuMemory = 0;
    QList<Process> m_processes;
    QVariantList m_memoryTrail, m_cpuTrail;
    double m_memory = 0, m_cpu = 0, m_available = 0;
    bool m_exact = true;
};

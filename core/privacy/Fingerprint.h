// SPDX-FileCopyrightText: 2026 AETHER contributors
// SPDX-License-Identifier: Apache-2.0

#pragma once

#include <QStringList>

// Script that makes a browser harder to recognise. Pages get slightly different
// canvas and audio results per site and session, and common instead of exact
// hardware details. It lowers the value of a fingerprint; it cannot hide one.
// One script serves all pages: the noise follows from the site shown in the tab
// and a number that changes with every start. Sites in `except` are left alone.
QString fingerprintScript(const QStringList &except);

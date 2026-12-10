// CodeCompare - shared helper for single-file compare windows.
#pragma once

#include "Types.h"

#include <QMainWindow>

class QWidget;

QMainWindow* createFileCompareWindow(const QString& leftPath, const QString& rightPath,
                                     const cc::CompareOptions& opts,
                                     QWidget* parent = nullptr);

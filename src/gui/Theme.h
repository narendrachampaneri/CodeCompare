// CodeCompare - colours for the diff view and status markers.
// Light and dark variants are picked from the application palette.
#pragma once

#include "Types.h"

#include <QColor>

enum class ThemeMode { System = 0, Light = 1, Dark = 2 };

struct Theme {
    bool dark = false;

    // Diff rows
    QColor equalBg;
    QColor changedBg, changedInline;
    QColor deletedBg, deletedInline;
    QColor insertedBg, insertedInline;
    QColor fillerBg, fillerHatch;
    QColor gutterBg, gutterText, gutterChangedText;
    QColor currentBlockMarker;

    // Overview bar
    QColor overviewBg, overviewViewport;

    // Folder tree status colours
    QColor statusModified, statusOnlyLeft, statusOnlyRight, statusIdentical,
        statusEquivalent, statusError, statusConflict;

    // Syntax token colours
    QColor tokenKeyword, tokenType, tokenString, tokenComment,
        tokenNumber, tokenPreprocessor, tokenAttribute;

    static const Theme& current();
    static void refresh();   // re-read the palette (e.g. after a system theme change)

    static void setMode(ThemeMode m);
    static ThemeMode mode();
    static void saveSettings();
    static void loadSettings();

    QColor statusColor(cc::EntryStatus s) const;
};

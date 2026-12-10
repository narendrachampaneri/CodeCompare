#include "Theme.h"

#include <QApplication>
#include <QPalette>
#include <QSettings>
#include <QStyle>
#include <QStyleHints>

namespace {

ThemeMode g_mode = ThemeMode::System;

QPalette lightPalette() {
    QPalette pal;
    pal.setColor(QPalette::Window, QColor(0xF0, 0xF0, 0xF0));
    pal.setColor(QPalette::WindowText, Qt::black);
    pal.setColor(QPalette::Base, Qt::white);
    pal.setColor(QPalette::AlternateBase, QColor(0xF7, 0xF7, 0xF7));
    pal.setColor(QPalette::ToolTipBase, QColor(0xFF, 0xFF, 0xDC));
    pal.setColor(QPalette::ToolTipText, Qt::black);
    pal.setColor(QPalette::Text, Qt::black);
    pal.setColor(QPalette::Button, QColor(0xF0, 0xF0, 0xF0));
    pal.setColor(QPalette::ButtonText, Qt::black);
    pal.setColor(QPalette::BrightText, Qt::red);
    pal.setColor(QPalette::Link, QColor(0x00, 0x68, 0xDA));
    pal.setColor(QPalette::Highlight, QColor(0x30, 0x8C, 0xC6));
    pal.setColor(QPalette::HighlightedText, Qt::white);
    return pal;
}

QPalette darkPalette() {
    QPalette pal;
    pal.setColor(QPalette::Window, QColor(0x2D, 0x2D, 0x2D));
    pal.setColor(QPalette::WindowText, QColor(0xE0, 0xE0, 0xE0));
    pal.setColor(QPalette::Base, QColor(0x1E, 0x1E, 0x1E));
    pal.setColor(QPalette::AlternateBase, QColor(0x2A, 0x2A, 0x2A));
    pal.setColor(QPalette::ToolTipBase, QColor(0x2D, 0x2D, 0x2D));
    pal.setColor(QPalette::ToolTipText, QColor(0xE0, 0xE0, 0xE0));
    pal.setColor(QPalette::Text, QColor(0xE0, 0xE0, 0xE0));
    pal.setColor(QPalette::Button, QColor(0x3C, 0x3C, 0x3C));
    pal.setColor(QPalette::ButtonText, QColor(0xE0, 0xE0, 0xE0));
    pal.setColor(QPalette::BrightText, QColor(0xFF, 0x44, 0x44));
    pal.setColor(QPalette::Link, QColor(0x58, 0x9D, 0xF6));
    pal.setColor(QPalette::Highlight, QColor(0x26, 0x4F, 0x78));
    pal.setColor(QPalette::HighlightedText, QColor(0xE0, 0xE0, 0xE0));
    pal.setColor(QPalette::Disabled, QPalette::Text, QColor(0x80, 0x80, 0x80));
    pal.setColor(QPalette::Disabled, QPalette::ButtonText, QColor(0x80, 0x80, 0x80));
    return pal;
}

Theme makeTheme() {
    Theme t;
    const QPalette pal = QApplication::palette();
    t.dark = pal.color(QPalette::Base).lightness() < 128;

    if (!t.dark) {
        t.equalBg = pal.color(QPalette::Base);
        t.changedBg = QColor(0xFF, 0xF4, 0xD6);
        t.changedInline = QColor(0xFF, 0xD8, 0x7A);
        t.deletedBg = QColor(0xFF, 0xE5, 0xE7);
        t.deletedInline = QColor(0xFF, 0xB3, 0xBA);
        t.insertedBg = QColor(0xE3, 0xF8, 0xE6);
        t.insertedInline = QColor(0xA8, 0xE6, 0xB4);
        t.fillerBg = QColor(0xF3, 0xF4, 0xF6);
        t.fillerHatch = QColor(0xDD, 0xDF, 0xE3);
        t.gutterBg = QColor(0xF7, 0xF7, 0xF8);
        t.gutterText = QColor(0x9A, 0x9F, 0xA6);
        t.gutterChangedText = QColor(0x44, 0x48, 0x50);
        t.currentBlockMarker = QColor(0x25, 0x63, 0xEB);
        t.overviewBg = QColor(0xF3, 0xF4, 0xF6);
        t.overviewViewport = QColor(0, 0, 0, 40);

        t.statusModified = QColor(0xB4, 0x5B, 0x00);
        t.statusOnlyLeft = QColor(0xC6, 0x28, 0x28);
        t.statusOnlyRight = QColor(0x1E, 0x7E, 0x34);
        t.statusIdentical = QColor(0x80, 0x86, 0x8E);
        t.statusEquivalent = QColor(0x4A, 0x6F, 0x9C);
        t.statusError = QColor(0xC6, 0x28, 0x28);
        t.statusConflict = QColor(0x7B, 0x3F, 0xB5);

        t.tokenKeyword = QColor(0x00, 0x00, 0xFF);
        t.tokenType = QColor(0x26, 0x7F, 0x99);
        t.tokenString = QColor(0xA3, 0x15, 0x15);
        t.tokenComment = QColor(0x00, 0x80, 0x00);
        t.tokenNumber = QColor(0x09, 0x86, 0x58);
        t.tokenPreprocessor = QColor(0xAF, 0x00, 0xDB);
        t.tokenAttribute = QColor(0x79, 0x5E, 0x26);
    } else {
        t.equalBg = pal.color(QPalette::Base);
        t.changedBg = QColor(0x4A, 0x3F, 0x1C);
        t.changedInline = QColor(0x8A, 0x6D, 0x1E);
        t.deletedBg = QColor(0x4B, 0x24, 0x28);
        t.deletedInline = QColor(0x8B, 0x34, 0x3D);
        t.insertedBg = QColor(0x1F, 0x41, 0x2A);
        t.insertedInline = QColor(0x2E, 0x77, 0x44);
        t.fillerBg = QColor(0x2A, 0x2C, 0x30);
        t.fillerHatch = QColor(0x3A, 0x3D, 0x42);
        t.gutterBg = QColor(0x25, 0x27, 0x2B);
        t.gutterText = QColor(0x75, 0x7B, 0x84);
        t.gutterChangedText = QColor(0xD0, 0xD4, 0xDA);
        t.currentBlockMarker = QColor(0x60, 0xA5, 0xFA);
        t.overviewBg = QColor(0x25, 0x27, 0x2B);
        t.overviewViewport = QColor(255, 255, 255, 45);

        t.statusModified = QColor(0xF0, 0xB4, 0x4C);
        t.statusOnlyLeft = QColor(0xF2, 0x7C, 0x7C);
        t.statusOnlyRight = QColor(0x6F, 0xCF, 0x8A);
        t.statusIdentical = QColor(0x8B, 0x92, 0x9B);
        t.statusEquivalent = QColor(0x8A, 0xB4, 0xE6);
        t.statusError = QColor(0xF2, 0x7C, 0x7C);
        t.statusConflict = QColor(0xC3, 0x9B, 0xF0);

        t.tokenKeyword = QColor(0x56, 0x9C, 0xD6);
        t.tokenType = QColor(0x4E, 0xC9, 0xB0);
        t.tokenString = QColor(0xCE, 0x91, 0x78);
        t.tokenComment = QColor(0x6A, 0x99, 0x55);
        t.tokenNumber = QColor(0xB5, 0xCE, 0xA8);
        t.tokenPreprocessor = QColor(0xC5, 0x86, 0xC0);
        t.tokenAttribute = QColor(0xDC, 0xDC, 0xAA);
    }
    return t;
}

Theme& instance() {
    static Theme t = makeTheme();
    return t;
}

} // namespace

const Theme& Theme::current() { return instance(); }

void Theme::refresh() { instance() = makeTheme(); }

void Theme::setMode(ThemeMode m) {
    g_mode = m;
    switch (m) {
    case ThemeMode::Light:
        QApplication::setPalette(lightPalette());
        break;
    case ThemeMode::Dark:
        QApplication::setPalette(darkPalette());
        break;
    case ThemeMode::System:
        QApplication::setPalette(QApplication::style()->standardPalette());
        break;
    }
    refresh();
}

ThemeMode Theme::mode() { return g_mode; }

void Theme::saveSettings() {
    QSettings s;
    s.setValue(QStringLiteral("theme"), static_cast<int>(g_mode));
}

void Theme::loadSettings() {
    QSettings s;
    int v = s.value(QStringLiteral("theme"), 0).toInt();
    if (v >= 0 && v <= 2)
        g_mode = static_cast<ThemeMode>(v);
    else
        g_mode = ThemeMode::System;
}

QColor Theme::statusColor(cc::EntryStatus s) const {
    switch (s) {
    case cc::EntryStatus::Identical: return statusIdentical;
    case cc::EntryStatus::Equivalent: return statusEquivalent;
    case cc::EntryStatus::Modified: return statusModified;
    case cc::EntryStatus::OnlyInLeft: return statusOnlyLeft;
    case cc::EntryStatus::OnlyInRight: return statusOnlyRight;
    case cc::EntryStatus::TypeMismatch: return statusConflict;
    case cc::EntryStatus::Error: return statusError;
    }
    return statusIdentical;
}

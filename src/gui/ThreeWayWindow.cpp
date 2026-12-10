#include "ThreeWayWindow.h"
#include "ThreeWayDiff.h"
#include "Types.h"

#include <QFileDialog>
#include <QHBoxLayout>
#include <QLabel>
#include <QLineEdit>
#include <QMessageBox>
#include <QPushButton>
#include <QSplitter>
#include <QStatusBar>
#include <QTextEdit>
#include <QToolBar>
#include <QVBoxLayout>

ThreeWayWindow::ThreeWayWindow(QWidget* parent) : QMainWindow(parent) {
    setWindowTitle("Three-Way Compare - CodeCompare");
    resize(1100, 700);

    auto* central = new QWidget;
    setCentralWidget(central);
    auto* mainLayout = new QVBoxLayout(central);

    // File selection toolbar.
    auto makeRow = [&](const QString& label, QLineEdit*& edit) {
        auto* row = new QHBoxLayout;
        row->addWidget(new QLabel(label));
        edit = new QLineEdit;
        edit->setPlaceholderText("Select file...");
        row->addWidget(edit, 1);
        auto* btn = new QPushButton("Browse...");
        row->addWidget(btn);
        connect(btn, &QPushButton::clicked, this, [this, &edit]() { browse(edit); });
        mainLayout->addLayout(row);
    };
    makeRow("Base:", baseEdit_);
    makeRow("Left:", leftEdit_);
    makeRow("Right:", rightEdit_);

    auto* btnRow = new QHBoxLayout;
    compareBtn_ = new QPushButton("Compare");
    mergeBtn_ = new QPushButton("Auto-Merge");
    btnRow->addWidget(compareBtn_);
    btnRow->addWidget(mergeBtn_);
    btnRow->addStretch();
    mainLayout->addLayout(btnRow);

    connect(compareBtn_, &QPushButton::clicked, this, &ThreeWayWindow::runCompare);
    connect(mergeBtn_, &QPushButton::clicked, this, &ThreeWayWindow::runMerge);

    // Three panes.
    auto* splitter = new QSplitter(Qt::Horizontal);
    auto makePane = [&](const QString& title, QTextEdit*& view) {
        auto* w = new QWidget;
        auto* vl = new QVBoxLayout(w);
        vl->setContentsMargins(0, 0, 0, 0);
        vl->addWidget(new QLabel(title));
        view = new QTextEdit;
        view->setReadOnly(true);
        view->setFont(QFont("Courier", 10));
        vl->addWidget(view);
        splitter->addWidget(w);
    };
    makePane("Base", baseView_);
    makePane("Left", leftView_);
    makePane("Right", rightView_);
    mainLayout->addWidget(splitter, 1);

    statusLabel_ = new QLabel;
    statusBar()->addWidget(statusLabel_, 1);
}

void ThreeWayWindow::setFiles(const QString& base, const QString& left, const QString& right) {
    baseEdit_->setText(base);
    leftEdit_->setText(left);
    rightEdit_->setText(right);
}

void ThreeWayWindow::browse(QLineEdit* edit) {
    QString path = QFileDialog::getOpenFileName(this, "Select File");
    if (!path.isEmpty()) edit->setText(path);
}

void ThreeWayWindow::runCompare() {
    if (baseEdit_->text().isEmpty() || leftEdit_->text().isEmpty() || rightEdit_->text().isEmpty()) {
        QMessageBox::warning(this, "Three-Way Compare", "Please select base, left and right files.");
        return;
    }

    cc::CompareOptions opt;
    auto r = cc::threeWayDiff(baseEdit_->text().toStdString(),
                               leftEdit_->text().toStdString(),
                               rightEdit_->text().toStdString(), opt);

    if (!r.message.empty()) {
        QMessageBox::warning(this, "Three-Way Compare", QString::fromStdString(r.message));
        return;
    }

    auto colorLine = [](const QString& text, const QColor& bg) {
        return QString("<div style='background:%1;padding:1px 4px;margin:0;white-space:pre'>%2</div>")
            .arg(bg.name(), text.toHtmlEscaped());
    };

    QString baseHtml, leftHtml, rightHtml;
    QColor eqColor("#ffffff"), leftColor("#d4edda"), rightColor("#cce5ff"),
           bothColor("#fff3cd"), conflictColor("#f8d7da");

    for (auto& row : r.rows) {
        auto baseLine = row.base >= 0 ? QString::fromStdString(r.base.lines[static_cast<std::size_t>(row.base)].text) : QString();
        auto leftLine = row.left >= 0 ? QString::fromStdString(r.left.lines[static_cast<std::size_t>(row.left)].text) : QString();
        auto rightLine = row.right >= 0 ? QString::fromStdString(r.right.lines[static_cast<std::size_t>(row.right)].text) : QString();

        QColor bg;
        switch (row.kind) {
            case cc::ThreeWayKind::Equal:       bg = eqColor; break;
            case cc::ThreeWayKind::LeftChanged:  bg = leftColor; break;
            case cc::ThreeWayKind::RightChanged: bg = rightColor; break;
            case cc::ThreeWayKind::BothChanged:  bg = bothColor; break;
            case cc::ThreeWayKind::Conflict:     bg = conflictColor; break;
        }

        baseHtml += colorLine(baseLine.isEmpty() ? " " : baseLine, bg);
        leftHtml += colorLine(leftLine.isEmpty() ? " " : leftLine, bg);
        rightHtml += colorLine(rightLine.isEmpty() ? " " : rightLine, bg);
    }

    baseView_->setHtml(baseHtml);
    leftView_->setHtml(leftHtml);
    rightView_->setHtml(rightHtml);

    statusLabel_->setText(QString("Rows: %1 | Conflicts: %2 | Auto-merged: %3")
        .arg(r.rows.size()).arg(r.conflicts).arg(r.autoMerged));
}

void ThreeWayWindow::runMerge() {
    if (baseEdit_->text().isEmpty() || leftEdit_->text().isEmpty() || rightEdit_->text().isEmpty()) {
        QMessageBox::warning(this, "Three-Way Compare", "Please select base, left and right files.");
        return;
    }

    cc::CompareOptions opt;
    auto r = cc::threeWayDiff(baseEdit_->text().toStdString(),
                               leftEdit_->text().toStdString(),
                               rightEdit_->text().toStdString(), opt);

    if (!r.message.empty()) {
        QMessageBox::warning(this, "Three-Way Compare", QString::fromStdString(r.message));
        return;
    }

    std::string merged = cc::threeWayMerge(r);

    QString savePath = QFileDialog::getSaveFileName(this, "Save Merged File");
    if (savePath.isEmpty()) return;

    QFile f(savePath);
    if (f.open(QIODevice::WriteOnly | QIODevice::Text)) {
        f.write(QByteArray::fromStdString(merged));
        f.close();
        statusLabel_->setText(QString("Merged file saved. Conflicts: %1").arg(r.conflicts));
    }
}

#include "FindBar.h"

#include <QCheckBox>
#include <QHBoxLayout>
#include <QKeyEvent>
#include <QLabel>
#include <QLineEdit>
#include <QPushButton>

FindBar::FindBar(QWidget* parent) : QWidget(parent) {
    auto* layout = new QHBoxLayout(this);
    layout->setContentsMargins(4, 2, 4, 2);
    layout->setSpacing(4);

    closeBtn_ = new QPushButton(QStringLiteral("×"), this);
    closeBtn_->setFixedSize(24, 24);
    closeBtn_->setFlat(true);
    closeBtn_->setToolTip(tr("Close (Esc)"));
    connect(closeBtn_, &QPushButton::clicked, this, &FindBar::deactivate);

    edit_ = new QLineEdit(this);
    edit_->setPlaceholderText(tr("Find..."));
    edit_->setClearButtonEnabled(true);
    connect(edit_, &QLineEdit::textChanged, this, [this](const QString& text) {
        emit findRequested(text, true, caseCheck_->isChecked());
    });
    connect(edit_, &QLineEdit::returnPressed, this, [this] {
        emit findRequested(edit_->text(), true, caseCheck_->isChecked());
    });

    prevBtn_ = new QPushButton(QStringLiteral("▲"), this);
    prevBtn_->setFixedSize(28, 24);
    prevBtn_->setToolTip(tr("Previous match (Shift+Enter)"));
    connect(prevBtn_, &QPushButton::clicked, this, [this] {
        emit findRequested(edit_->text(), false, caseCheck_->isChecked());
    });

    nextBtn_ = new QPushButton(QStringLiteral("▼"), this);
    nextBtn_->setFixedSize(28, 24);
    nextBtn_->setToolTip(tr("Next match (Enter)"));
    connect(nextBtn_, &QPushButton::clicked, this, [this] {
        emit findRequested(edit_->text(), true, caseCheck_->isChecked());
    });

    caseCheck_ = new QCheckBox(tr("Aa"), this);
    caseCheck_->setToolTip(tr("Case sensitive"));
    connect(caseCheck_, &QCheckBox::toggled, this, [this] {
        emit findRequested(edit_->text(), true, caseCheck_->isChecked());
    });

    countLabel_ = new QLabel(this);
    countLabel_->setMinimumWidth(60);

    layout->addWidget(closeBtn_);
    layout->addWidget(edit_, 1);
    layout->addWidget(prevBtn_);
    layout->addWidget(nextBtn_);
    layout->addWidget(caseCheck_);
    layout->addWidget(countLabel_);

    hide();
}

void FindBar::activate() {
    show();
    edit_->setFocus();
    edit_->selectAll();
}

void FindBar::deactivate() {
    hide();
    countLabel_->clear();
    emit closed();
}

void FindBar::setMatchCount(int current, int total) {
    if (total == 0)
        countLabel_->setText(edit_->text().isEmpty() ? QString() : tr("No matches"));
    else
        countLabel_->setText(tr("%1 of %2").arg(current).arg(total));
}

QString FindBar::searchText() const { return edit_->text(); }

bool FindBar::caseSensitive() const { return caseCheck_->isChecked(); }

void FindBar::keyPressEvent(QKeyEvent* e) {
    if (e->key() == Qt::Key_Escape) {
        deactivate();
        return;
    }
    if (e->key() == Qt::Key_Return || e->key() == Qt::Key_Enter) {
        const bool forward = !(e->modifiers() & Qt::ShiftModifier);
        emit findRequested(edit_->text(), forward, caseCheck_->isChecked());
        return;
    }
    QWidget::keyPressEvent(e);
}

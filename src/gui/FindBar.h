#pragma once

#include <QWidget>

class QCheckBox;
class QKeyEvent;
class QLabel;
class QLineEdit;
class QPushButton;

class FindBar : public QWidget {
    Q_OBJECT
public:
    explicit FindBar(QWidget* parent = nullptr);

    void activate();
    void deactivate();
    void setMatchCount(int current, int total);
    QString searchText() const;
    bool caseSensitive() const;

signals:
    void findRequested(const QString& text, bool forward, bool caseSensitive);
    void closed();

protected:
    void keyPressEvent(QKeyEvent* e) override;

private:
    QLineEdit* edit_;
    QPushButton* prevBtn_;
    QPushButton* nextBtn_;
    QPushButton* closeBtn_;
    QCheckBox* caseCheck_;
    QLabel* countLabel_;
};

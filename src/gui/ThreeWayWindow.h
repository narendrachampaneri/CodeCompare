#pragma once

#include <QMainWindow>

class QTextEdit;
class QPushButton;
class QLineEdit;
class QLabel;

class ThreeWayWindow : public QMainWindow {
    Q_OBJECT
public:
    explicit ThreeWayWindow(QWidget* parent = nullptr);
    void setFiles(const QString& base, const QString& left, const QString& right);

private:
    void browse(QLineEdit* edit);
    void runCompare();
    void runMerge();

    QLineEdit* baseEdit_ = nullptr;
    QLineEdit* leftEdit_ = nullptr;
    QLineEdit* rightEdit_ = nullptr;
    QTextEdit* baseView_ = nullptr;
    QTextEdit* leftView_ = nullptr;
    QTextEdit* rightView_ = nullptr;
    QLabel* statusLabel_ = nullptr;
    QPushButton* compareBtn_ = nullptr;
    QPushButton* mergeBtn_ = nullptr;
};

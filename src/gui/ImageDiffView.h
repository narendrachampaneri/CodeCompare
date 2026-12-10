#pragma once

#include <QImage>
#include <QLabel>
#include <QPixmap>
#include <QScrollArea>
#include <QWidget>

class QComboBox;
class QSlider;

class ImageDiffView : public QWidget {
    Q_OBJECT
public:
    explicit ImageDiffView(QWidget* parent = nullptr);

    void showImages(const QString& leftPath, const QString& rightPath);
    void clear();

    static bool isImageFile(const QString& path);

private:
    enum class Mode { SideBySide, Difference, Overlay };

    void updateView();
    QImage makeDiffImage(const QImage& a, const QImage& b);

    QLabel* leftLabel_;
    QLabel* rightLabel_;
    QLabel* diffLabel_;
    QScrollArea* leftScroll_;
    QScrollArea* rightScroll_;
    QScrollArea* diffScroll_;
    QComboBox* modeCombo_;
    QSlider* opacitySlider_;

    QImage leftImg_, rightImg_;
    Mode mode_ = Mode::SideBySide;
};

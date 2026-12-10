#include "ImageDiffView.h"

#include <QComboBox>
#include <QFileInfo>
#include <QHBoxLayout>
#include <QSlider>
#include <QVBoxLayout>

static const QStringList kImageExts = {
    "png", "jpg", "jpeg", "bmp", "gif", "ico", "svg", "tiff", "tif", "webp"
};

bool ImageDiffView::isImageFile(const QString& path) {
    QString ext = QFileInfo(path).suffix().toLower();
    return kImageExts.contains(ext);
}

ImageDiffView::ImageDiffView(QWidget* parent) : QWidget(parent) {
    auto* top = new QHBoxLayout;
    modeCombo_ = new QComboBox;
    modeCombo_->addItem(tr("Side by Side"));
    modeCombo_->addItem(tr("Difference"));
    modeCombo_->addItem(tr("Overlay"));
    top->addWidget(modeCombo_);

    opacitySlider_ = new QSlider(Qt::Horizontal);
    opacitySlider_->setRange(0, 100);
    opacitySlider_->setValue(50);
    opacitySlider_->setVisible(false);
    top->addWidget(opacitySlider_);
    top->addStretch();

    leftLabel_ = new QLabel;
    rightLabel_ = new QLabel;
    diffLabel_ = new QLabel;
    leftLabel_->setAlignment(Qt::AlignCenter);
    rightLabel_->setAlignment(Qt::AlignCenter);
    diffLabel_->setAlignment(Qt::AlignCenter);

    leftScroll_ = new QScrollArea;
    leftScroll_->setWidget(leftLabel_);
    leftScroll_->setWidgetResizable(true);
    rightScroll_ = new QScrollArea;
    rightScroll_->setWidget(rightLabel_);
    rightScroll_->setWidgetResizable(true);
    diffScroll_ = new QScrollArea;
    diffScroll_->setWidget(diffLabel_);
    diffScroll_->setWidgetResizable(true);

    auto* panes = new QHBoxLayout;
    panes->addWidget(leftScroll_);
    panes->addWidget(rightScroll_);
    panes->addWidget(diffScroll_);
    diffScroll_->setVisible(false);

    auto* layout = new QVBoxLayout(this);
    layout->addLayout(top);
    layout->addLayout(panes);

    connect(modeCombo_, QOverload<int>::of(&QComboBox::currentIndexChanged), this, [this](int idx) {
        mode_ = static_cast<Mode>(idx);
        updateView();
    });
    connect(opacitySlider_, &QSlider::valueChanged, this, [this]() { updateView(); });
}

void ImageDiffView::showImages(const QString& leftPath, const QString& rightPath) {
    leftImg_ = QImage(leftPath);
    rightImg_ = QImage(rightPath);
    updateView();
}

void ImageDiffView::clear() {
    leftImg_ = rightImg_ = QImage();
    leftLabel_->clear();
    rightLabel_->clear();
    diffLabel_->clear();
}

QImage ImageDiffView::makeDiffImage(const QImage& a, const QImage& b) {
    int w = qMax(a.width(), b.width());
    int h = qMax(a.height(), b.height());
    QImage ai = a.convertToFormat(QImage::Format_ARGB32);
    QImage bi = b.convertToFormat(QImage::Format_ARGB32);
    QImage out(w, h, QImage::Format_ARGB32);
    out.fill(Qt::black);

    for (int y = 0; y < h; ++y) {
        for (int x = 0; x < w; ++x) {
            QRgb ca = (x < ai.width() && y < ai.height()) ? ai.pixel(x, y) : qRgba(0,0,0,0);
            QRgb cb = (x < bi.width() && y < bi.height()) ? bi.pixel(x, y) : qRgba(0,0,0,0);
            int dr = qAbs(qRed(ca) - qRed(cb));
            int dg = qAbs(qGreen(ca) - qGreen(cb));
            int db = qAbs(qBlue(ca) - qBlue(cb));
            int da = qAbs(qAlpha(ca) - qAlpha(cb));
            int diff = (dr + dg + db + da);
            if (diff == 0) {
                out.setPixel(x, y, qRgb(40, 40, 40));
            } else {
                int v = qMin(255, diff);
                out.setPixel(x, y, qRgb(v, 0, 0));
            }
        }
    }
    return out;
}

void ImageDiffView::updateView() {
    bool sideBySide = (mode_ == Mode::SideBySide);
    bool diff = (mode_ == Mode::Difference);
    bool overlay = (mode_ == Mode::Overlay);

    leftScroll_->setVisible(sideBySide);
    rightScroll_->setVisible(sideBySide);
    diffScroll_->setVisible(diff || overlay);
    opacitySlider_->setVisible(overlay);

    if (sideBySide) {
        if (!leftImg_.isNull()) leftLabel_->setPixmap(QPixmap::fromImage(leftImg_));
        if (!rightImg_.isNull()) rightLabel_->setPixmap(QPixmap::fromImage(rightImg_));
    } else if (diff) {
        QImage d = makeDiffImage(leftImg_, rightImg_);
        diffLabel_->setPixmap(QPixmap::fromImage(d));
    } else {
        // Overlay with opacity slider.
        double alpha = opacitySlider_->value() / 100.0;
        int w = qMax(leftImg_.width(), rightImg_.width());
        int h = qMax(leftImg_.height(), rightImg_.height());
        QImage out(w, h, QImage::Format_ARGB32);
        out.fill(Qt::white);
        QImage li = leftImg_.convertToFormat(QImage::Format_ARGB32);
        QImage ri = rightImg_.convertToFormat(QImage::Format_ARGB32);
        for (int y = 0; y < h; ++y) {
            for (int x = 0; x < w; ++x) {
                QRgb ca = (x < li.width() && y < li.height()) ? li.pixel(x, y) : qRgba(255,255,255,255);
                QRgb cb = (x < ri.width() && y < ri.height()) ? ri.pixel(x, y) : qRgba(255,255,255,255);
                int r = static_cast<int>(qRed(ca) * (1.0 - alpha) + qRed(cb) * alpha);
                int g = static_cast<int>(qGreen(ca) * (1.0 - alpha) + qGreen(cb) * alpha);
                int b = static_cast<int>(qBlue(ca) * (1.0 - alpha) + qBlue(cb) * alpha);
                out.setPixel(x, y, qRgb(r, g, b));
            }
        }
        diffLabel_->setPixmap(QPixmap::fromImage(out));
    }
}

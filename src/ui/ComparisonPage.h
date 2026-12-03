#ifndef MINI_HUFFMAN_UI_COMPARISONPAGE_H
#define MINI_HUFFMAN_UI_COMPARISONPAGE_H

#include "HuffmanSession.h"

#include <QApplication>
#include <QClipboard>
#include <QGridLayout>
#include <QHBoxLayout>
#include <QLabel>
#include <QPainter>
#include <QPlainTextEdit>
#include <QPushButton>
#include <QTimer>
#include <QVBoxLayout>
#include <QWidget>
#include <algorithm>

namespace minihuff::ui {

class CompressionGaugeWidget : public QWidget {
    Q_OBJECT
public:
    explicit CompressionGaugeWidget(QWidget* parent = nullptr) : QWidget(parent) {
        setFixedSize(196, 176);
    }

    void setSavings(double pctSaved, bool active) {
        pctSaved_ = pctSaved;
        active_ = active;
        update();
    }

protected:
    void paintEvent(QPaintEvent*) override {
        QPainter p(this);
        p.setRenderHint(QPainter::Antialiasing, true);

        const int ringSize = 112;
        const int x = (width() - ringSize) / 2;
        const int y = 14;
        const QRectF arcRect(x, y, ringSize, ringSize);

        QPen trackPen(QColor("#23304C"), 10, Qt::SolidLine, Qt::RoundCap);
        p.setPen(trackPen);
        p.drawArc(arcRect, 0, 360 * 16);

        if (active_) {
            const double clamped = std::max(0.0, std::min(100.0, pctSaved_));
            const int spanAngle = static_cast<int>(-(clamped / 100.0) * 360.0 * 16.0);
            const QColor arcColor = pctSaved_ >= 0.0 ? QColor("#14B8A6") : QColor("#F59E0B");
            QPen fillPen(arcColor, 10, Qt::SolidLine, Qt::RoundCap);
            p.setPen(fillPen);
            p.drawArc(arcRect, 90 * 16, spanAngle);
        }

        p.setPen(QColor("#F8FAFC"));
        QFont valFont("Consolas", 17, QFont::Bold);
        p.setFont(valFont);
        const QString pctText = active_ ? QString("%1%").arg(pctSaved_, 0, 'f', 1) : "—";
        p.drawText(arcRect, Qt::AlignCenter, pctText);

        p.setPen(QColor("#94A3B8"));
        p.setFont(QFont("Segoe UI", 9, QFont::DemiBold));
        p.drawText(QRectF(0, y + ringSize + 14, width(), 24),
                   Qt::AlignHCenter | Qt::AlignTop,
                   "Space Saved (Payload)");
    }

private:
    double pctSaved_ = 0.0;
    bool active_ = false;
};

class ComparisonPage : public QWidget {
    Q_OBJECT
public:
    explicit ComparisonPage(HuffmanSession* session, QWidget* parent = nullptr)
        : QWidget(parent), session_(session) {
        auto* root = new QVBoxLayout(this);
        root->setContentsMargins(24, 20, 24, 24);
        root->setSpacing(16);

        // Verification Banner
        auto* verCard = makeCard(this);
        auto* verLay = new QHBoxLayout(verCard);
        verLay->setContentsMargins(18, 14, 18, 14);
        verStatusLbl_ = new QLabel("Verification Status: Waiting for compression", verCard);
        verStatusLbl_->setStyleSheet("font-size: 15px; font-weight: 700; color: #94A3B8;");
        copyReportBtn_ = new QPushButton("Copy Full Report", verCard);
        copyReportBtn_->setObjectName("SecondaryButton");
        copyReportBtn_->setEnabled(false);
        verLay->addWidget(verStatusLbl_);
        verLay->addStretch();
        verLay->addWidget(copyReportBtn_);
        root->addWidget(verCard);

        // Middle Row: Circular Compression Gauge + Statistics Grid
        auto* midRow = new QHBoxLayout();
        midRow->setSpacing(14);

        auto* gaugeCard = makeCard(this);
        auto* gaugeLay = new QVBoxLayout(gaugeCard);
        gaugeLay->setContentsMargins(14, 14, 14, 14);
        gaugeLay->setAlignment(Qt::AlignCenter);
        gauge_ = new CompressionGaugeWidget(gaugeCard);
        gaugeLay->addWidget(gauge_);
        midRow->addWidget(gaugeCard);

        auto* statsCard = makeCard(this);
        auto* grid = new QGridLayout(statsCard);
        grid->setContentsMargins(18, 16, 18, 16);
        grid->setSpacing(12);

        auto addBox = [&](int r, int c, const QString& label, QLabel*& val) {
            auto* inner = new QFrame(statsCard);
            inner->setObjectName("InnerCard");
            auto* bl = new QVBoxLayout(inner);
            bl->setContentsMargins(14, 10, 14, 10);
            auto* l = new QLabel(label, inner);
            l->setObjectName("MetricLabel");
            val = new QLabel("—", inner);
            val->setStyleSheet("font-size: 16px; font-weight: 700; color: #F8FAFC;");
            bl->addWidget(l);
            bl->addWidget(val);
            grid->addWidget(inner, r, c);
        };

        addBox(0, 0, "Original Data Size (bits)", origBitsVal_);
        addBox(0, 1, "Compressed Data Size (bits)", payloadBitsVal_);
        addBox(0, 2, "Unique Symbols", uniqueVal_);
        addBox(1, 0, "Average Code Length", avgLenVal_);
        addBox(1, 1, "Compression Ratio (%)", ratioVal_);
        addBox(1, 2, "Space Saved (%)", savedVal_);
        addBox(2, 0, "Est. Header Metadata (bits)", headerBitsVal_);
        addBox(2, 1, "Est. Total File Size (bits)", totalFileBitsVal_);
        addBox(2, 2, "File-Level Overhead Note", overheadNoteVal_);
        overheadNoteVal_->setStyleSheet("font-size: 12px; color: #94A3B8;");
        overheadNoteVal_->setWordWrap(true);

        midRow->addWidget(statsCard, 1);
        root->addLayout(midRow);

        // Side-by-Side Text Comparison
        auto* textCard = makeCard(this);
        auto* textLay = new QHBoxLayout(textCard);
        textLay->setContentsMargins(18, 16, 18, 16);
        textLay->setSpacing(14);

        auto* leftCol = new QVBoxLayout();
        auto* origTitle = new QLabel("Original Input Text", textCard);
        origTitle->setObjectName("SectionTitle");
        origTextEdit_ = new QPlainTextEdit(textCard);
        origTextEdit_->setReadOnly(true);
        origTextEdit_->setFont(QFont("Consolas", 10));
        leftCol->addWidget(origTitle);
        leftCol->addWidget(origTextEdit_);

        auto* rightCol = new QVBoxLayout();
        auto* decTitle = new QLabel("Decoded Output Text", textCard);
        decTitle->setObjectName("SectionTitle");
        decTextEdit_ = new QPlainTextEdit(textCard);
        decTextEdit_->setReadOnly(true);
        decTextEdit_->setFont(QFont("Consolas", 10));
        rightCol->addWidget(decTitle);
        rightCol->addWidget(decTextEdit_);

        textLay->addLayout(leftCol, 1);
        textLay->addLayout(rightCol, 1);
        root->addWidget(textCard, 1);

        connect(copyReportBtn_, &QPushButton::clicked, this, &ComparisonPage::copyFullReport);
        connect(session_, &HuffmanSession::sessionUpdated, this, &ComparisonPage::refresh);
        connect(session_, &HuffmanSession::decodingUpdated, this, [this]() { refresh(); });
        refresh();
    }

public slots:
    void refresh() {
        if (!session_->hasData()) {
            verStatusLbl_->setText("Verification Status: Waiting for compression");
            verStatusLbl_->setStyleSheet("font-size: 15px; font-weight: 700; color: #94A3B8;");
            copyReportBtn_->setEnabled(false);
            if (gauge_) gauge_->setSavings(0.0, false);
            origTextEdit_->clear();
            decTextEdit_->clear();
            return;
        }
        copyReportBtn_->setEnabled(true);

        const auto& comp = session_->compression();
        const bool match = session_->isVerifiedMatch();

        if (session_->decoding().status != HUFF_OK) {
            verStatusLbl_->setText("Verification Status: DECODING ERROR (" +
                                   QString::fromUtf8(session_->decoding().error_message) + ")");
            verStatusLbl_->setStyleSheet("font-size: 15px; font-weight: 700; color: #F87171;");
        } else if (match) {
            verStatusLbl_->setText("Verification Status: 100% Exact Byte-for-Byte Match");
            verStatusLbl_->setStyleSheet("font-size: 15px; font-weight: 700; color: #14B8A6;");
        } else {
            verStatusLbl_->setText("Verification Status: MISMATCH between original and decoded bytes");
            verStatusLbl_->setStyleSheet("font-size: 15px; font-weight: 700; color: #F59E0B;");
        }

        origBitsVal_->setText(QString::number(comp.original_size_bits) + " bits");
        payloadBitsVal_->setText(QString::number(comp.encoded_payload_bits) + " bits");
        uniqueVal_->setText(QString::number(comp.unique_symbol_count));
        avgLenVal_->setText(QString::number(comp.average_code_length, 'f', 3) + " bits/byte");

        if (comp.original_size_bits == 0 || comp.encoded_payload_bits == 0) {
            ratioVal_->setText("N/A");
            savedVal_->setText("N/A");
            if (gauge_) gauge_->setSavings(0.0, false);
        } else {
            const double pctOfOriginal =
                (static_cast<double>(comp.encoded_payload_bits) /
                 static_cast<double>(comp.original_size_bits)) * 100.0;
            ratioVal_->setText(
                QString("%1% of orig (%2 : 1)")
                    .arg(pctOfOriginal, 0, 'f', 2)
                    .arg(comp.compression_ratio, 0, 'f', 2));
            savedVal_->setText(QString::number(comp.percentage_saved, 'f', 2) + "%");
            savedVal_->setStyleSheet(
                comp.percentage_saved >= 0.0
                    ? "font-size: 16px; font-weight: 700; color: #14B8A6;"
                    : "font-size: 16px; font-weight: 700; color: #F59E0B;");
            if (gauge_) gauge_->setSavings(comp.percentage_saved, true);
        }

        const size_t totalWithHeader = comp.encoded_payload_bits + comp.estimated_header_bits;
        headerBitsVal_->setText(QString::number(comp.estimated_header_bits) + " bits");
        totalFileBitsVal_->setText(QString::number(totalWithHeader) + " bits");

        if (comp.original_size_bits == 0) {
            overheadNoteVal_->setText("Empty input (0 payload bits).");
        } else if (totalWithHeader > comp.original_size_bits) {
            overheadNoteVal_->setText("With metadata header, small inputs exceed original size.");
        } else {
            const double fileSaved =
                ((static_cast<double>(comp.original_size_bits) - totalWithHeader) /
                 comp.original_size_bits) * 100.0;
            overheadNoteVal_->setText(
                QString("Net file savings incl. header: %1%").arg(fileSaved, 0, 'f', 2));
        }

        origTextEdit_->setPlainText(session_->originalText());
        decTextEdit_->setPlainText(session_->decodedText());
    }

private slots:
    void copyFullReport() {
        if (!session_->hasData()) return;
        const auto& comp = session_->compression();
        const double pctOfOrig =
            (comp.original_size_bits > 0)
                ? (static_cast<double>(comp.encoded_payload_bits) /
                   static_cast<double>(comp.original_size_bits)) * 100.0
                : 0.0;

        QString report;
        report += "=== Mini Huffman Compressor — Full Output Report ===\n\n";
        report += "1. Original Input Text:\n" + session_->originalText() + "\n\n";
        report += "2. Character Frequency Table & 3. Constructed Huffman Codes:\n";
        for (size_t i = 0; i < comp.code_table_len; ++i) {
            const auto& e = comp.code_table[i];
            char labelBuf[64];
            huff_format_byte_label(e.symbol, labelBuf, sizeof(labelBuf));
            report += QString("  %1  | freq=%2 | code=%3 (%4 bits)\n")
                          .arg(QString::fromUtf8(labelBuf), -18)
                          .arg(e.frequency, -5)
                          .arg(QString::fromUtf8(e.code))
                          .arg(e.code_length);
        }
        report += "\n4. Encoded Binary String:\n";
        report += (comp.bitstring ? QString::fromUtf8(comp.bitstring) : QString()) + "\n\n";
        report += "5. Decoded Text:\n" + session_->decodedText() + "\n\n";
        report += QString("6. Original Data Size:   %1 bits\n").arg(comp.original_size_bits);
        report += QString("7. Compressed Data Size: %1 bits\n").arg(comp.encoded_payload_bits);
        report += QString("8. Compression Ratio:    %1% of original (%2% saved, %3 : 1)\n")
                      .arg(pctOfOrig, 0, 'f', 2)
                      .arg(comp.percentage_saved, 0, 'f', 2)
                      .arg(comp.compression_ratio, 0, 'f', 2);

        QApplication::clipboard()->setText(report);
        copyReportBtn_->setText("Copied!");
        QTimer::singleShot(1500, this, [this]() {
            if (copyReportBtn_) copyReportBtn_->setText("Copy Full Report");
        });
    }

private:
    HuffmanSession* session_ = nullptr;
    CompressionGaugeWidget* gauge_ = nullptr;
    QLabel* verStatusLbl_ = nullptr;
    QPushButton* copyReportBtn_ = nullptr;
    QLabel* origBitsVal_ = nullptr;
    QLabel* payloadBitsVal_ = nullptr;
    QLabel* uniqueVal_ = nullptr;
    QLabel* avgLenVal_ = nullptr;
    QLabel* ratioVal_ = nullptr;
    QLabel* savedVal_ = nullptr;
    QLabel* headerBitsVal_ = nullptr;
    QLabel* totalFileBitsVal_ = nullptr;
    QLabel* overheadNoteVal_ = nullptr;
    QPlainTextEdit* origTextEdit_ = nullptr;
    QPlainTextEdit* decTextEdit_ = nullptr;
};

}  // namespace minihuff::ui

#endif  // MINI_HUFFMAN_UI_COMPARISONPAGE_H

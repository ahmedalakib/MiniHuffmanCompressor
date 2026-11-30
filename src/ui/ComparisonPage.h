#ifndef MINI_HUFFMAN_UI_COMPARISONPAGE_H
#define MINI_HUFFMAN_UI_COMPARISONPAGE_H

#include "HuffmanSession.h"

#include <QGridLayout>
#include <QHBoxLayout>
#include <QLabel>
#include <QPlainTextEdit>
#include <QVBoxLayout>
#include <QWidget>

namespace minihuff::ui {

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
        verLay->addWidget(verStatusLbl_);
        verLay->addStretch();
        root->addWidget(verCard);

        // Statistics Grid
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

        addBox(0, 0, "Original Size (bits)", origBitsVal_);
        addBox(0, 1, "Encoded Payload Size (bits)", payloadBitsVal_);
        addBox(0, 2, "Unique Symbols", uniqueVal_);
        addBox(1, 0, "Average Code Length", avgLenVal_);
        addBox(1, 1, "Compression Ratio (Payload)", ratioVal_);
        addBox(1, 2, "Percentage Saved (Payload)", savedVal_);
        addBox(2, 0, "Est. Header Metadata (bits)", headerBitsVal_);
        addBox(2, 1, "Est. Total File Size (bits)", totalFileBitsVal_);
        addBox(2, 2, "File-Level Overhead Note", overheadNoteVal_);
        overheadNoteVal_->setStyleSheet("font-size: 12px; color: #94A3B8;");
        overheadNoteVal_->setWordWrap(true);

        root->addWidget(statsCard);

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

        connect(session_, &HuffmanSession::sessionUpdated, this, &ComparisonPage::refresh);
        connect(session_, &HuffmanSession::decodingUpdated, this, [this]() { refresh(); });
        refresh();
    }

public slots:
    void refresh() {
        if (!session_->hasData()) {
            verStatusLbl_->setText("Verification Status: Waiting for compression");
            verStatusLbl_->setStyleSheet("font-size: 15px; font-weight: 700; color: #94A3B8;");
            origTextEdit_->clear();
            decTextEdit_->clear();
            return;
        }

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
        } else {
            ratioVal_->setText(QString::number(comp.compression_ratio, 'f', 2) + " : 1");
            savedVal_->setText(QString::number(comp.percentage_saved, 'f', 2) + "%");
            savedVal_->setStyleSheet(
                comp.percentage_saved >= 0.0
                    ? "font-size: 16px; font-weight: 700; color: #14B8A6;"
                    : "font-size: 16px; font-weight: 700; color: #F59E0B;");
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

private:
    HuffmanSession* session_ = nullptr;
    QLabel* verStatusLbl_ = nullptr;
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

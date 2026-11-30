#ifndef MINI_HUFFMAN_UI_DECODINGPAGE_H
#define MINI_HUFFMAN_UI_DECODINGPAGE_H

#include "HuffmanSession.h"

#include <QHBoxLayout>
#include <QHeaderView>
#include <QLabel>
#include <QPlainTextEdit>
#include <QPushButton>
#include <QSplitter>
#include <QTableWidget>
#include <QVBoxLayout>
#include <QWidget>
#include <algorithm>

namespace minihuff::ui {

class DecodingPage : public QWidget {
    Q_OBJECT
public:
    explicit DecodingPage(HuffmanSession* session, QWidget* parent = nullptr)
        : QWidget(parent), session_(session) {
        auto* root = new QVBoxLayout(this);
        root->setContentsMargins(24, 20, 24, 24);
        root->setSpacing(14);

        auto* splitter = new QSplitter(Qt::Vertical, this);

        // Top Card: Bitstream Input + Decoded Output
        auto* ioCard = makeCard(splitter);
        auto* ioLay = new QVBoxLayout(ioCard);
        ioLay->setContentsMargins(16, 14, 16, 14);
        ioLay->setSpacing(10);

        auto* cols = new QHBoxLayout();
        cols->setSpacing(14);

        auto* leftCol = new QVBoxLayout();
        auto* bitTitle = new QLabel("Encoded Bit Sequence (Editable for Testing)", ioCard);
        bitTitle->setObjectName("SectionTitle");
        bitInput_ = new QPlainTextEdit(ioCard);
        bitInput_->setPlaceholderText("Enter a binary bitstring ('0' and '1') to decode...");
        bitInput_->setFont(QFont("Consolas", 10));
        leftCol->addWidget(bitTitle);
        leftCol->addWidget(bitInput_);

        auto* rightCol = new QVBoxLayout();
        auto* outTitle = new QLabel("Decoded Output Text", ioCard);
        outTitle->setObjectName("SectionTitle");
        decodedOut_ = new QPlainTextEdit(ioCard);
        decodedOut_->setReadOnly(true);
        decodedOut_->setFont(QFont("Consolas", 10));
        rightCol->addWidget(outTitle);
        rightCol->addWidget(decodedOut_);

        cols->addLayout(leftCol, 1);
        cols->addLayout(rightCol, 1);
        ioLay->addLayout(cols, 1);

        statusLbl_ = new QLabel("Compress text first, then decode or test bitstreams here.", ioCard);
        statusLbl_->setObjectName("MutedText");
        statusLbl_->setWordWrap(true);
        ioLay->addWidget(statusLbl_);

        auto* btnRow = new QHBoxLayout();
        decodeBtn_ = new QPushButton("Decode Bitstream", ioCard);
        decodeBtn_->setObjectName("PrimaryButton");
        useCurrentBtn_ = new QPushButton("Load Current Compressed Bits", ioCard);
        useCurrentBtn_->setObjectName("SecondaryButton");
        testInvalidBtn_ = new QPushButton("Test Invalid Bitstream", ioCard);
        testInvalidBtn_->setObjectName("SecondaryButton");

        btnRow->addWidget(decodeBtn_);
        btnRow->addWidget(useCurrentBtn_);
        btnRow->addWidget(testInvalidBtn_);
        btnRow->addStretch();
        ioLay->addLayout(btnRow);

        // Bottom Card: Step-by-Step Decoding Explanation
        auto* traceCard = makeCard(splitter);
        auto* traceLay = new QVBoxLayout(traceCard);
        traceLay->setContentsMargins(16, 14, 16, 14);
        traceLay->setSpacing(8);

        auto* traceTitle = new QLabel("Step-by-Step Decoding Trace (Tree Traversal from Root to Leaf)", traceCard);
        traceTitle->setObjectName("SectionTitle");
        traceNote_ = new QLabel("", traceCard);
        traceNote_->setObjectName("MutedText");

        traceTable_ = new QTableWidget(0, 4, traceCard);
        traceTable_->setHorizontalHeaderLabels(
            {"Step", "Bits Consumed [Start..End]", "Matched Code Path", "Decoded Symbol"});
        traceTable_->horizontalHeader()->setSectionResizeMode(QHeaderView::Stretch);
        traceTable_->verticalHeader()->setVisible(false);
        traceTable_->setEditTriggers(QAbstractItemView::NoEditTriggers);
        traceTable_->setAlternatingRowColors(true);

        traceLay->addWidget(traceTitle);
        traceLay->addWidget(traceNote_);
        traceLay->addWidget(traceTable_, 1);

        splitter->addWidget(ioCard);
        splitter->addWidget(traceCard);
        splitter->setStretchFactor(0, 2);
        splitter->setStretchFactor(1, 3);
        root->addWidget(splitter, 1);

        connect(decodeBtn_, &QPushButton::clicked, this, [this]() {
            QString err;
            const QString bits = bitInput_->toPlainText().trimmed();
            session_->decodeCustomBitstring(bits, err);
        });

        connect(useCurrentBtn_, &QPushButton::clicked, this, [this]() {
            if (!session_->hasData()) return;
            const auto& comp = session_->compression();
            bitInput_->setPlainText(comp.bitstring ? QString::fromUtf8(comp.bitstring) : QString());
            QString err;
            session_->decodeCustomBitstring(bitInput_->toPlainText(), err);
        });

        connect(testInvalidBtn_, &QPushButton::clicked, this, [this]() {
            bitInput_->setPlainText("010X101");
            QString err;
            session_->decodeCustomBitstring(bitInput_->toPlainText(), err);
        });

        connect(session_, &HuffmanSession::sessionUpdated, this, &DecodingPage::onSessionUpdated);
        connect(session_, &HuffmanSession::decodingUpdated, this, &DecodingPage::onDecodingUpdated);
        onSessionUpdated();
    }

private slots:
    void onSessionUpdated() {
        const bool ready = session_->hasData();
        decodeBtn_->setEnabled(ready);
        useCurrentBtn_->setEnabled(ready);
        testInvalidBtn_->setEnabled(ready);

        if (!ready) {
            bitInput_->clear();
            decodedOut_->clear();
            traceTable_->setRowCount(0);
            statusLbl_->setText("No Huffman tree active. Compress text on the Text Input page first.");
            statusLbl_->setStyleSheet("color: #94A3B8;");
            return;
        }

        const auto& comp = session_->compression();
        bitInput_->setPlainText(comp.bitstring ? QString::fromUtf8(comp.bitstring) : QString());
        populateTrace(true, "Decoded cleanly using the C11 Huffman tree.");
    }

    void onDecodingUpdated(bool ok, const QString& message) {
        populateTrace(ok, message);
    }

private:
    void populateTrace(bool ok, const QString& message) {
        if (!ok) {
            decodedOut_->clear();
            traceTable_->setRowCount(0);
            traceNote_->setText("Decoding halted due to bitstream validation error.");
            statusLbl_->setText("Error: " + message);
            statusLbl_->setStyleSheet("color: #F87171; font-weight: 600;");
            return;
        }

        const auto& dec = session_->decoding();
        decodedOut_->setPlainText(session_->decodedText());
        statusLbl_->setText(
            QString("Success: %1 (%2 byte(s) restored)").arg(message).arg(dec.decoded_len));
        statusLbl_->setStyleSheet("color: #14B8A6; font-weight: 600;");

        const int rows = std::min<int>(static_cast<int>(dec.decode_step_count), 250);
        if (dec.decode_step_count > 250) {
            traceNote_->setText(
                QString("Showing first 250 of %1 decoding steps (root-to-leaf tree walks).")
                    .arg(dec.decode_step_count));
        } else {
            traceNote_->setText(
                QString("Showing all %1 root-to-leaf tree traversal steps.").arg(dec.decode_step_count));
        }

        traceTable_->setRowCount(rows);
        for (int i = 0; i < rows; ++i) {
            const auto& st = dec.decode_steps[i];
            traceTable_->setItem(i, 0, new QTableWidgetItem(QString::number(i + 1)));
            traceTable_->setItem(
                i, 1, new QTableWidgetItem(QString("[%1 .. %2]").arg(st.bit_start).arg(st.bit_end)));

            auto* codeItem = new QTableWidgetItem(QString::fromUtf8(st.matched_code));
            codeItem->setForeground(QColor("#8B5CF6"));
            codeItem->setFont(QFont("Consolas", 10, QFont::Bold));
            traceTable_->setItem(i, 2, codeItem);

            traceTable_->setItem(i, 3, new QTableWidgetItem(formatSymbolQString(st.decoded_byte)));
        }
    }

    HuffmanSession* session_ = nullptr;
    QPlainTextEdit* bitInput_ = nullptr;
    QPlainTextEdit* decodedOut_ = nullptr;
    QLabel* statusLbl_ = nullptr;
    QLabel* traceNote_ = nullptr;
    QPushButton* decodeBtn_ = nullptr;
    QPushButton* useCurrentBtn_ = nullptr;
    QPushButton* testInvalidBtn_ = nullptr;
    QTableWidget* traceTable_ = nullptr;
};

}  // namespace minihuff::ui

#endif  // MINI_HUFFMAN_UI_DECODINGPAGE_H

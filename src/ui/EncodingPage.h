#ifndef MINI_HUFFMAN_UI_ENCODINGPAGE_H
#define MINI_HUFFMAN_UI_ENCODINGPAGE_H

#include "HuffmanSession.h"

#include <QApplication>
#include <QClipboard>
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
#include <cstring>

namespace minihuff::ui {

class EncodingPage : public QWidget {
    Q_OBJECT
public:
    explicit EncodingPage(HuffmanSession* session, QWidget* parent = nullptr)
        : QWidget(parent), session_(session) {
        auto* root = new QVBoxLayout(this);
        root->setContentsMargins(24, 20, 24, 24);
        root->setSpacing(14);

        // Metrics Strip
        auto* statsCard = makeCard(this);
        auto* statsLay = new QHBoxLayout(statsCard);
        statsLay->setContentsMargins(18, 12, 18, 12);
        statsLay->setSpacing(24);

        origBitsLbl_ = new QLabel("Original: 0 bits", statsCard);
        origBitsLbl_->setStyleSheet("color: #F8FAFC; font-weight: 600;");
        payloadBitsLbl_ = new QLabel("Encoded Payload: 0 bits", statsCard);
        payloadBitsLbl_->setStyleSheet("color: #14B8A6; font-weight: 700;");
        headerBitsLbl_ = new QLabel("Est. Container Header: 0 bits", statsCard);
        headerBitsLbl_->setStyleSheet("color: #94A3B8; font-weight: 500;");

        auto* copyBtn = new QPushButton("Copy Bitstream", statsCard);
        copyBtn->setObjectName("SecondaryButton");

        statsLay->addWidget(origBitsLbl_);
        statsLay->addWidget(payloadBitsLbl_);
        statsLay->addWidget(headerBitsLbl_);
        statsLay->addStretch();
        statsLay->addWidget(copyBtn);
        root->addWidget(statsCard);

        auto* splitter = new QSplitter(Qt::Vertical, this);

        // Original vs Binary Sequence
        auto* topCard = makeCard(splitter);
        auto* topLay = new QHBoxLayout(topCard);
        topLay->setContentsMargins(16, 14, 16, 14);
        topLay->setSpacing(14);

        auto* leftCol = new QVBoxLayout();
        auto* origTitle = new QLabel("Original Input Text", topCard);
        origTitle->setObjectName("SectionTitle");
        origEdit_ = new QPlainTextEdit(topCard);
        origEdit_->setReadOnly(true);
        origEdit_->setFont(QFont("Consolas", 10));
        leftCol->addWidget(origTitle);
        leftCol->addWidget(origEdit_);

        auto* rightCol = new QVBoxLayout();
        auto* binTitle = new QLabel("Generated Binary Bitstream", topCard);
        binTitle->setObjectName("SectionTitle");
        bitEdit_ = new QPlainTextEdit(topCard);
        bitEdit_->setReadOnly(true);
        bitEdit_->setFont(QFont("Consolas", 10));
        bitEdit_->setStyleSheet("color: #14B8A6;");
        rightCol->addWidget(binTitle);
        rightCol->addWidget(bitEdit_);

        topLay->addLayout(leftCol, 1);
        topLay->addLayout(rightCol, 1);

        // Visual Breakdown: How Characters Become Bits
        auto* mapCard = makeCard(splitter);
        auto* mapLay = new QVBoxLayout(mapCard);
        mapLay->setContentsMargins(16, 14, 16, 14);
        auto* mapTitle = new QLabel("Visual Step-by-Step Mapping (How Input Bytes Become Bits)", mapCard);
        mapTitle->setObjectName("SectionTitle");
        mappingNote_ = new QLabel("", mapCard);
        mappingNote_->setObjectName("MutedText");

        breakdownTable_ = new QTableWidget(0, 5, mapCard);
        breakdownTable_->setHorizontalHeaderLabels(
            {"Index", "Input Byte / Symbol", "Original (8-bit)", "Huffman Code", "Bit Range"});
        breakdownTable_->horizontalHeader()->setSectionResizeMode(QHeaderView::Stretch);
        breakdownTable_->verticalHeader()->setVisible(false);
        breakdownTable_->setEditTriggers(QAbstractItemView::NoEditTriggers);
        breakdownTable_->setAlternatingRowColors(true);

        mapLay->addWidget(mapTitle);
        mapLay->addWidget(mappingNote_);
        mapLay->addWidget(breakdownTable_, 1);

        splitter->addWidget(topCard);
        splitter->addWidget(mapCard);
        splitter->setStretchFactor(0, 2);
        splitter->setStretchFactor(1, 3);
        root->addWidget(splitter, 1);

        connect(copyBtn, &QPushButton::clicked, this, [this]() {
            if (!bitEdit_->toPlainText().isEmpty()) {
                QApplication::clipboard()->setText(bitEdit_->toPlainText());
            }
        });

        connect(session_, &HuffmanSession::sessionUpdated, this, &EncodingPage::refresh);
        refresh();
    }

public slots:
    void refresh() {
        if (!session_->hasData()) {
            origBitsLbl_->setText("Original: 0 bits");
            payloadBitsLbl_->setText("Encoded Payload: 0 bits");
            headerBitsLbl_->setText("Est. Container Header: 0 bits");
            origEdit_->clear();
            bitEdit_->clear();
            breakdownTable_->setRowCount(0);
            mappingNote_->setText("Compress text to inspect the character-to-bit encoding trace.");
            return;
        }

        const auto& comp = session_->compression();
        origBitsLbl_->setText(QString("Original: %1 bits").arg(comp.original_size_bits));
        payloadBitsLbl_->setText(QString("Encoded Payload: %1 bits").arg(comp.encoded_payload_bits));
        headerBitsLbl_->setText(
            QString("Est. File Header Overhead: %1 bits (Total w/ Header: %2 bits)")
                .arg(comp.estimated_header_bits)
                .arg(comp.encoded_payload_bits + comp.estimated_header_bits));

        origEdit_->setPlainText(session_->originalText());
        bitEdit_->setPlainText(comp.bitstring ? QString::fromUtf8(comp.bitstring) : QString());

        // Fast lookup table for codes
        const HuffCodeEntry* codeMap[256] = {};
        for (size_t i = 0; i < comp.code_table_len; ++i) {
            codeMap[comp.code_table[i].symbol] = &comp.code_table[i];
        }

        const QByteArray& raw = session_->originalBytes();
        const int previewRows = std::min<int>(raw.size(), 250);
        if (raw.size() > 250) {
            mappingNote_->setText(
                QString("Showing first 250 of %1 input bytes (each byte replaces 8 fixed bits with its variable-length prefix code).")
                    .arg(raw.size()));
        } else {
            mappingNote_->setText(
                QString("Showing all %1 input bytes mapped from 8-bit fixed representation to Huffman prefix codes.")
                    .arg(raw.size()));
        }

        breakdownTable_->setRowCount(previewRows);
        size_t bitOffset = 0;
        for (int i = 0; i < previewRows; ++i) {
            const uint8_t b = static_cast<uint8_t>(raw[i]);
            const HuffCodeEntry* entry = codeMap[b];
            const QString code = entry ? QString::fromUtf8(entry->code) : "?";
            const size_t len = entry ? entry->code_length : 0;

            QString fixed8;
            for (int bit = 7; bit >= 0; --bit) {
                fixed8.append(((b >> bit) & 1U) ? '1' : '0');
            }

            breakdownTable_->setItem(i, 0, new QTableWidgetItem(QString::number(i)));
            breakdownTable_->setItem(i, 1, new QTableWidgetItem(formatSymbolQString(b)));
            breakdownTable_->setItem(i, 2, new QTableWidgetItem(fixed8));

            auto* codeItem = new QTableWidgetItem(code);
            codeItem->setForeground(QColor("#14B8A6"));
            codeItem->setFont(QFont("Consolas", 10, QFont::Bold));
            breakdownTable_->setItem(i, 3, codeItem);

            const QString rangeStr = len > 0
                                         ? QString("[%1 .. %2]").arg(bitOffset).arg(bitOffset + len - 1)
                                         : "-";
            breakdownTable_->setItem(i, 4, new QTableWidgetItem(rangeStr));
            bitOffset += len;
        }
    }

private:
    HuffmanSession* session_ = nullptr;
    QLabel* origBitsLbl_ = nullptr;
    QLabel* payloadBitsLbl_ = nullptr;
    QLabel* headerBitsLbl_ = nullptr;
    QLabel* mappingNote_ = nullptr;
    QPlainTextEdit* origEdit_ = nullptr;
    QPlainTextEdit* bitEdit_ = nullptr;
    QTableWidget* breakdownTable_ = nullptr;
};

}  // namespace minihuff::ui

#endif  // MINI_HUFFMAN_UI_ENCODINGPAGE_H

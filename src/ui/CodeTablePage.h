#ifndef MINI_HUFFMAN_UI_CODETABLEPAGE_H
#define MINI_HUFFMAN_UI_CODETABLEPAGE_H

#include "HuffmanSession.h"

#include <QHBoxLayout>
#include <QHeaderView>
#include <QLabel>
#include <QPushButton>
#include <QTableWidget>
#include <QVBoxLayout>
#include <QWidget>

namespace minihuff::ui {

class CodeTablePage : public QWidget {
    Q_OBJECT
public:
    explicit CodeTablePage(HuffmanSession* session, QWidget* parent = nullptr)
        : QWidget(parent), session_(session) {
        auto* root = new QVBoxLayout(this);
        root->setContentsMargins(24, 20, 24, 24);
        root->setSpacing(16);

        auto* card = makeCard(this);
        auto* lay = new QVBoxLayout(card);
        lay->setContentsMargins(18, 16, 18, 16);
        lay->setSpacing(12);

        auto* headerRow = new QHBoxLayout();
        auto* title = new QLabel("Generated Prefix-Free Huffman Code Table", card);
        title->setObjectName("SectionTitle");

        highlightBtn_ = new QPushButton("Highlight Selected Path in Tree", card);
        highlightBtn_->setObjectName("TealButton");
        highlightBtn_->setEnabled(false);

        headerRow->addWidget(title);
        headerRow->addStretch();
        headerRow->addWidget(highlightBtn_);
        lay->addLayout(headerRow);

        auto* hint = new QLabel(
            "Select any row to highlight that character's root-to-leaf path in the Huffman Tree Visualization.",
            card);
        hint->setObjectName("MutedText");
        lay->addWidget(hint);

        table_ = new QTableWidget(0, 5, card);
        table_->setHorizontalHeaderLabels(
            {"Symbol", "Frequency", "Huffman Code", "Code Length (bits)", "Total Bits (Freq × Len)"});
        table_->horizontalHeader()->setSectionResizeMode(QHeaderView::Stretch);
        table_->verticalHeader()->setVisible(false);
        table_->setEditTriggers(QAbstractItemView::NoEditTriggers);
        table_->setSelectionBehavior(QAbstractItemView::SelectRows);
        table_->setSelectionMode(QAbstractItemView::SingleSelection);
        table_->setAlternatingRowColors(true);
        lay->addWidget(table_, 1);

        root->addWidget(card, 1);

        connect(table_, &QTableWidget::itemSelectionChanged, this, [this]() {
            const int row = table_->currentRow();
            if (row >= 0 && row < rowBytes_.size()) {
                highlightBtn_->setEnabled(true);
                session_->selectSymbol(rowBytes_[row]);
            } else {
                highlightBtn_->setEnabled(false);
            }
        });

        connect(highlightBtn_, &QPushButton::clicked, this, [this]() {
            const int row = table_->currentRow();
            if (row >= 0 && row < rowBytes_.size()) {
                session_->selectSymbol(rowBytes_[row]);
                emit navigateToTree();
            }
        });

        connect(session_, &HuffmanSession::sessionUpdated, this, &CodeTablePage::refresh);
        refresh();
    }

signals:
    void navigateToTree();

public slots:
    void refresh() {
        rowBytes_.clear();
        highlightBtn_->setEnabled(false);
        if (!session_->hasData()) {
            table_->setRowCount(0);
            return;
        }

        const auto& comp = session_->compression();
        table_->setRowCount(static_cast<int>(comp.code_table_len));

        for (size_t i = 0; i < comp.code_table_len; ++i) {
            const auto& e = comp.code_table[i];
            rowBytes_.push_back(static_cast<int>(e.symbol));

            const int r = static_cast<int>(i);
            table_->setItem(r, 0, new QTableWidgetItem(formatSymbolQString(e.symbol)));
            table_->setItem(r, 1, new QTableWidgetItem(QString::number(e.frequency)));

            auto* codeItem = new QTableWidgetItem(QString::fromUtf8(e.code));
            codeItem->setForeground(QColor("#14B8A6"));
            codeItem->setFont(QFont("Consolas", 10, QFont::Bold));
            table_->setItem(r, 2, codeItem);

            table_->setItem(r, 3, new QTableWidgetItem(QString::number(e.code_length)));
            table_->setItem(r, 4, new QTableWidgetItem(QString::number(e.frequency * e.code_length)));
        }
    }

private:
    HuffmanSession* session_ = nullptr;
    QTableWidget* table_ = nullptr;
    QPushButton* highlightBtn_ = nullptr;
    QVector<int> rowBytes_;
};

}  // namespace minihuff::ui

#endif  // MINI_HUFFMAN_UI_CODETABLEPAGE_H

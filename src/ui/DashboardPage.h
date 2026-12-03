#ifndef MINI_HUFFMAN_UI_DASHBOARDPAGE_H
#define MINI_HUFFMAN_UI_DASHBOARDPAGE_H

#include "HuffmanSession.h"

#include <QGridLayout>
#include <QHBoxLayout>
#include <QHeaderView>
#include <QLabel>
#include <QPushButton>
#include <QTableWidget>
#include <QVBoxLayout>
#include <QWidget>

namespace minihuff::ui {

class DashboardPage : public QWidget {
    Q_OBJECT
public:
    explicit DashboardPage(HuffmanSession* session, QWidget* parent = nullptr)
        : QWidget(parent), session_(session) {
        auto* root = new QVBoxLayout(this);
        root->setContentsMargins(24, 20, 24, 24);
        root->setSpacing(18);

        // Hero Banner Card
        auto* hero = makeCard(this);
        auto* heroLay = new QHBoxLayout(hero);
        heroLay->setContentsMargins(22, 18, 22, 18);

        auto* heroText = new QVBoxLayout();
        heroText->setSpacing(6);
        auto* appName = new QLabel("Mini Huffman Compressor", hero);
        appName->setStyleSheet("font-size: 20px; font-weight: 700; color: #F8FAFC;");
        auto* appDesc = new QLabel(
            "Educational text compression studio powered by a pure C11 Huffman Coding engine "
            "and an interactive Qt 6 visualization workspace. Inspect frequencies, step through "
            "min-heap merges, trace bitstreams, and verify lossless round-trip decoding.",
            hero);
        appDesc->setWordWrap(true);
        appDesc->setStyleSheet("color: #94A3B8; font-size: 13px; line-height: 1.4;");
        heroText->addWidget(appName);
        heroText->addWidget(appDesc);

        auto* startBtn = new QPushButton("Open Text Input", hero);
        startBtn->setObjectName("PrimaryButton");
        auto* treeBtn = new QPushButton("Explore Tree", hero);
        treeBtn->setObjectName("TealButton");
        auto* btnCol = new QVBoxLayout();
        btnCol->setSpacing(8);
        btnCol->addWidget(startBtn);
        btnCol->addWidget(treeBtn);

        heroLay->addLayout(heroText, 1);
        heroLay->addSpacing(18);
        heroLay->addLayout(btnCol);
        root->addWidget(hero);

        // Metric Cards
        auto* grid = new QGridLayout();
        grid->setSpacing(16);

        auto makeMetricCard = [&](const QString& title, const QString& accentHex, QLabel*& valOut) {
            auto* c = makeCard(this);
            auto* l = new QVBoxLayout(c);
            l->setContentsMargins(18, 16, 18, 16);
            l->setSpacing(6);

            auto* accentBar = new QFrame(c);
            accentBar->setFixedSize(36, 3);
            accentBar->setStyleSheet(QString("background-color: %1; border-radius: 1px;").arg(accentHex));

            auto* lbl = new QLabel(title, c);
            lbl->setObjectName("MetricLabel");
            valOut = new QLabel("0", c);
            valOut->setObjectName("MetricValue");
            valOut->setStyleSheet(QString("font-size: 24px; font-weight: 700; color: %1;").arg(accentHex));
            l->addWidget(accentBar);
            l->addWidget(lbl);
            l->addWidget(valOut);
            return c;
        };

        grid->addWidget(makeMetricCard("Total Compression Operations", "#8B5CF6", totalOpsVal_), 0, 0);
        grid->addWidget(makeMetricCard("Original Bytes Processed", "#F8FAFC", origCharsVal_), 0, 1);
        grid->addWidget(makeMetricCard("Encoded Payload Bits", "#14B8A6", encodedBitsVal_), 0, 2);
        root->addLayout(grid);

        // Recent Activity Card
        auto* actCard = makeCard(this);
        auto* actLay = new QVBoxLayout(actCard);
        actLay->setContentsMargins(18, 16, 18, 16);
        actLay->setSpacing(10);

        auto* actTitle = new QLabel("Recent Compression Activity", actCard);
        actTitle->setObjectName("SectionTitle");
        actLay->addWidget(actTitle);

        emptyLabel_ = new QLabel(
            "No compression operations yet. Go to Text Input and compress text to see live metrics.",
            actCard);
        emptyLabel_->setObjectName("MutedText");
        emptyLabel_->setWordWrap(true);
        actLay->addWidget(emptyLabel_);

        table_ = new QTableWidget(0, 6, actCard);
        table_->setHorizontalHeaderLabels(
            {"Time", "Input Preview", "Original Bits", "Encoded Bits", "Ratio", "Verification"});
        table_->horizontalHeader()->setSectionResizeMode(1, QHeaderView::Stretch);
        table_->horizontalHeader()->setStretchLastSection(true);
        table_->verticalHeader()->setVisible(false);
        table_->setEditTriggers(QAbstractItemView::NoEditTriggers);
        table_->setSelectionBehavior(QAbstractItemView::SelectRows);
        table_->setAlternatingRowColors(true);
        actLay->addWidget(table_, 1);

        root->addWidget(actCard, 1);

        connect(startBtn, &QPushButton::clicked, this, &DashboardPage::navigateToTextInput);
        connect(treeBtn, &QPushButton::clicked, this, &DashboardPage::navigateToTree);
        connect(session_, &HuffmanSession::sessionUpdated, this, &DashboardPage::refresh);
        refresh();
    }

signals:
    void navigateToTextInput();
    void navigateToTree();

public slots:
    void refresh() {
        totalOpsVal_->setText(QString::number(session_->totalOperations()));
        origCharsVal_->setText(QString::number(session_->cumulativeInputBytes()));
        encodedBitsVal_->setText(QString::number(session_->cumulativeEncodedBits()));

        const auto& hist = session_->history();
        table_->setRowCount(static_cast<int>(hist.size()));
        emptyLabel_->setVisible(hist.isEmpty());
        table_->setVisible(!hist.isEmpty());

        for (int i = 0; i < static_cast<int>(hist.size()); ++i) {
            const auto& h = hist[i];
            table_->setItem(i, 0, new QTableWidgetItem(h.timestamp.toString("HH:mm:ss")));
            table_->setItem(i, 1, new QTableWidgetItem(h.preview));
            table_->setItem(i, 2, new QTableWidgetItem(QString::number(h.originalBits)));
            table_->setItem(i, 3, new QTableWidgetItem(QString::number(h.encodedBits)));
            table_->setItem(i, 4, new QTableWidgetItem(
                h.ratio > 0.0 ? QString::number(h.ratio, 'f', 2) + " : 1" : "N/A"));
            auto* ver = new QTableWidgetItem(h.verified ? "Exact Match" : "Mismatch");
            ver->setForeground(h.verified ? QColor("#14B8A6") : QColor("#F87171"));
            table_->setItem(i, 5, ver);
        }
    }

private:
    HuffmanSession* session_ = nullptr;
    QLabel* totalOpsVal_ = nullptr;
    QLabel* origCharsVal_ = nullptr;
    QLabel* encodedBitsVal_ = nullptr;
    QLabel* emptyLabel_ = nullptr;
    QTableWidget* table_ = nullptr;
};

}  // namespace minihuff::ui

#endif  // MINI_HUFFMAN_UI_DASHBOARDPAGE_H

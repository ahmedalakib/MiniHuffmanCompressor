#ifndef MINI_HUFFMAN_UI_FREQUENCYPAGE_H
#define MINI_HUFFMAN_UI_FREQUENCYPAGE_H

#include "HuffmanSession.h"

#include <QHBoxLayout>
#include <QHeaderView>
#include <QLabel>
#include <QPainter>
#include <QPainterPath>
#include <QSplitter>
#include <QTableWidget>
#include <QVBoxLayout>
#include <QWidget>
#include <algorithm>
#include <vector>

namespace minihuff::ui {

struct FreqBarItem {
    QString label;
    uint64_t count = 0;
};

/**
 * @brief Custom QPainter bar chart displaying character/byte frequencies.
 */
class FrequencyBarChart : public QWidget {
    Q_OBJECT
public:
    explicit FrequencyBarChart(QWidget* parent = nullptr) : QWidget(parent) {
        setMinimumHeight(240);
    }

    void setItems(std::vector<FreqBarItem> items) {
        items_ = std::move(items);
        update();
    }

protected:
    void paintEvent(QPaintEvent*) override {
        QPainter p(this);
        p.setRenderHint(QPainter::Antialiasing, true);

        const QRect area = rect().adjusted(12, 12, -12, -12);
        if (items_.empty()) {
            p.setPen(QColor("#94A3B8"));
            p.setFont(QFont("Segoe UI", 11));
            p.drawText(area, Qt::AlignCenter,
                       "No frequency data available. Compress text to generate the frequency chart.");
            return;
        }

        // Show top 20 most frequent symbols so bars stay clean and readable
        const int count = std::min<int>(static_cast<int>(items_.size()), 20);
        uint64_t maxFreq = 1;
        for (int i = 0; i < count; ++i) {
            maxFreq = std::max(maxFreq, items_[i].count);
        }

        const int bottomMargin = 34;
        const int topMargin = 24;
        const int plotH = std::max(40, area.height() - bottomMargin - topMargin);
        const int plotTop = area.top() + topMargin;
        const int plotBottom = plotTop + plotH;

        const double slotW = static_cast<double>(area.width()) / count;
        const double barW = std::min(40.0, std::max(10.0, slotW * 0.62));

        // Subtle baseline
        p.setPen(QPen(QColor("#222D45"), 1.0));
        p.drawLine(area.left(), plotBottom, area.right(), plotBottom);

        for (int i = 0; i < count; ++i) {
            const double cx = area.left() + slotW * (i + 0.5);
            const double ratio = static_cast<double>(items_[i].count) / static_cast<double>(maxFreq);
            const double h = std::max(4.0, plotH * ratio);

            QRectF barRect(cx - barW / 2.0, plotBottom - h, barW, h);
            QPainterPath path;
            path.addRoundedRect(barRect, 5, 5);

            QLinearGradient grad(barRect.topLeft(), barRect.bottomLeft());
            grad.setColorAt(0.0, QColor("#8B5CF6"));
            grad.setColorAt(1.0, QColor("#14B8A6"));
            p.fillPath(path, grad);

            // Count label above bar
            p.setPen(QColor("#F8FAFC"));
            p.setFont(QFont("Segoe UI", 9, QFont::Bold));
            p.drawText(QRectF(cx - slotW / 2.0, barRect.top() - 20, slotW, 18),
                       Qt::AlignCenter, QString::number(items_[i].count));

            // Symbol label below bar
            p.setPen(QColor("#94A3B8"));
            p.setFont(QFont("Consolas", 9));
            QString shortLbl = items_[i].label;
            if (shortLbl.startsWith("UTF-8 byte ")) {
                shortLbl = shortLbl.mid(11);
            } else if (shortLbl == "SPACE") {
                shortLbl = "SPC";
            } else if (shortLbl.contains(" (")) {
                shortLbl = shortLbl.section(' ', 0, 0);
            }
            p.drawText(QRectF(cx - slotW / 2.0, plotBottom + 6, slotW, 22),
                       Qt::AlignCenter, shortLbl);
        }
    }

private:
    std::vector<FreqBarItem> items_;
};

class FrequencyPage : public QWidget {
    Q_OBJECT
public:
    explicit FrequencyPage(HuffmanSession* session, QWidget* parent = nullptr)
        : QWidget(parent), session_(session) {
        auto* root = new QVBoxLayout(this);
        root->setContentsMargins(24, 20, 24, 24);
        root->setSpacing(16);

        // Summary Bar
        auto* summaryCard = makeCard(this);
        auto* sumLay = new QHBoxLayout(summaryCard);
        sumLay->setContentsMargins(18, 14, 18, 14);
        sumLay->setSpacing(24);

        uniqueVal_ = new QLabel("Unique Symbols: 0", summaryCard);
        uniqueVal_->setStyleSheet("font-size: 14px; font-weight: 700; color: #8B5CF6;");
        totalVal_ = new QLabel("Total Bytes: 0", summaryCard);
        totalVal_->setStyleSheet("font-size: 14px; font-weight: 700; color: #14B8A6;");
        sumLay->addWidget(uniqueVal_);
        sumLay->addWidget(totalVal_);
        sumLay->addStretch();
        root->addWidget(summaryCard);

        auto* splitter = new QSplitter(Qt::Vertical, this);

        // Table Card
        auto* tableCard = makeCard(splitter);
        auto* tLay = new QVBoxLayout(tableCard);
        tLay->setContentsMargins(16, 14, 16, 14);
        auto* tTitle = new QLabel("Character / Byte Frequency Table", tableCard);
        tTitle->setObjectName("SectionTitle");
        table_ = new QTableWidget(0, 4, tableCard);
        table_->setHorizontalHeaderLabels({"Symbol", "Hex Value", "Frequency", "Probability (%)"});
        table_->horizontalHeader()->setSectionResizeMode(QHeaderView::Stretch);
        table_->verticalHeader()->setVisible(false);
        table_->setEditTriggers(QAbstractItemView::NoEditTriggers);
        table_->setAlternatingRowColors(true);
        tLay->addWidget(tTitle);
        tLay->addWidget(table_);

        // Chart Card
        auto* chartCard = makeCard(splitter);
        auto* cLay = new QVBoxLayout(chartCard);
        cLay->setContentsMargins(16, 14, 16, 14);
        auto* cTitle = new QLabel("Frequency Distribution Bar Chart (Top 20)", chartCard);
        cTitle->setObjectName("SectionTitle");
        chart_ = new FrequencyBarChart(chartCard);
        cLay->addWidget(cTitle);
        cLay->addWidget(chart_);

        splitter->addWidget(tableCard);
        splitter->addWidget(chartCard);
        splitter->setStretchFactor(0, 3);
        splitter->setStretchFactor(1, 2);
        root->addWidget(splitter, 1);

        connect(session_, &HuffmanSession::sessionUpdated, this, &FrequencyPage::refresh);
        refresh();
    }

public slots:
    void refresh() {
        if (!session_->hasData()) {
            uniqueVal_->setText("Unique Symbols: 0");
            totalVal_->setText("Total Bytes: 0");
            table_->setRowCount(0);
            chart_->setItems({});
            return;
        }

        const auto& comp = session_->compression();
        uniqueVal_->setText(QString("Unique Symbols: %1").arg(comp.unique_symbol_count));
        totalVal_->setText(QString("Total Bytes: %1").arg(comp.input_byte_count));

        struct Row {
            uint8_t sym;
            uint64_t freq;
        };
        std::vector<Row> rows;
        for (int i = 0; i < 256; ++i) {
            if (comp.frequencies[i] > 0) {
                rows.push_back({static_cast<uint8_t>(i), comp.frequencies[i]});
            }
        }
        std::sort(rows.begin(), rows.end(), [](const Row& a, const Row& b) {
            return a.freq != b.freq ? a.freq > b.freq : a.sym < b.sym;
        });

        table_->setRowCount(static_cast<int>(rows.size()));
        std::vector<FreqBarItem> bars;
        bars.reserve(rows.size());

        for (int r = 0; r < static_cast<int>(rows.size()); ++r) {
            const auto& item = rows[r];
            const QString symLabel = formatSymbolQString(item.sym);
            const QString hexLabel = QString("0x%1").arg(item.sym, 2, 16, QChar('0')).toUpper();
            const double prob = comp.input_byte_count > 0
                                    ? (100.0 * static_cast<double>(item.freq) /
                                       static_cast<double>(comp.input_byte_count))
                                    : 0.0;

            table_->setItem(r, 0, new QTableWidgetItem(symLabel));
            table_->setItem(r, 1, new QTableWidgetItem(hexLabel));
            table_->setItem(r, 2, new QTableWidgetItem(QString::number(item.freq)));
            table_->setItem(r, 3, new QTableWidgetItem(QString::number(prob, 'f', 2) + "%"));

            bars.push_back({symLabel, item.freq});
        }

        chart_->setItems(std::move(bars));
    }

private:
    HuffmanSession* session_ = nullptr;
    QLabel* uniqueVal_ = nullptr;
    QLabel* totalVal_ = nullptr;
    QTableWidget* table_ = nullptr;
    FrequencyBarChart* chart_ = nullptr;
};

}  // namespace minihuff::ui

#endif  // MINI_HUFFMAN_UI_FREQUENCYPAGE_H

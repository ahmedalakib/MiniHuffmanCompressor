#ifndef MINI_HUFFMAN_UI_TREEVISUALIZERPAGE_H
#define MINI_HUFFMAN_UI_TREEVISUALIZERPAGE_H

#include "HuffmanSession.h"
#include "HuffmanTreeView.h"

#include <QComboBox>
#include <QHBoxLayout>
#include <QLabel>
#include <QPushButton>
#include <QTimer>
#include <QVBoxLayout>
#include <QWidget>

namespace minihuff::ui {

class TreeVisualizerPage : public QWidget {
    Q_OBJECT
public:
    explicit TreeVisualizerPage(HuffmanSession* session, QWidget* parent = nullptr)
        : QWidget(parent), session_(session), playTimer_(new QTimer(this)) {
        playTimer_->setInterval(850);

        auto* root = new QVBoxLayout(this);
        root->setContentsMargins(20, 16, 20, 20);
        root->setSpacing(12);

        // Top Control Bar (Highlight Character + Legend)
        auto* topCard = makeCard(this);
        auto* topLay = new QHBoxLayout(topCard);
        topLay->setContentsMargins(14, 10, 14, 10);
        topLay->setSpacing(12);

        auto* hlLbl = new QLabel("Highlight Path for Symbol:", topCard);
        hlLbl->setObjectName("MutedText");
        symbolCombo_ = new QComboBox(topCard);
        symbolCombo_->setMinimumWidth(190);

        auto* legendLbl = new QLabel(
            "Edges: Left = 0 (#8B5CF6), Right = 1 (#6366F1)  |  "
            "Selected Pair: Amber  |  Highlighted Path: Teal (#14B8A6)",
            topCard);
        legendLbl->setObjectName("MutedText");

        topLay->addWidget(hlLbl);
        topLay->addWidget(symbolCombo_);
        topLay->addStretch();
        topLay->addWidget(legendLbl);
        root->addWidget(topCard);

        // Tree Graphics Canvas
        treeView_ = new HuffmanTreeView(this);
        root->addWidget(treeView_, 1);

        // Step Explanation & Playback Bar
        auto* ctrlCard = makeCard(this);
        auto* ctrlLay = new QVBoxLayout(ctrlCard);
        ctrlLay->setContentsMargins(16, 12, 16, 12);
        ctrlLay->setSpacing(10);

        auto* expRow = new QHBoxLayout();
        stepCounterLbl_ = new QLabel("Step 0 / 0", ctrlCard);
        stepCounterLbl_->setStyleSheet("color: #8B5CF6; font-weight: 700; min-width: 90px;");
        explanationLbl_ = new QLabel("Compress text first to step through tree construction.", ctrlCard);
        explanationLbl_->setWordWrap(true);
        explanationLbl_->setStyleSheet("color: #F8FAFC;");
        expRow->addWidget(stepCounterLbl_);
        expRow->addWidget(explanationLbl_, 1);
        ctrlLay->addLayout(expRow);

        auto* btnRow = new QHBoxLayout();
        startBtn_ = new QPushButton("Start", ctrlCard);
        prevBtn_ = new QPushButton("Previous", ctrlCard);
        nextBtn_ = new QPushButton("Next", ctrlCard);
        playBtn_ = new QPushButton("Play", ctrlCard);
        pauseBtn_ = new QPushButton("Pause", ctrlCard);
        finalBtn_ = new QPushButton("Final Tree", ctrlCard);
        fitBtn_ = new QPushButton("Fit View", ctrlCard);

        for (auto* b : {startBtn_, prevBtn_, nextBtn_, pauseBtn_, finalBtn_, fitBtn_}) {
            b->setObjectName("SecondaryButton");
        }
        playBtn_->setObjectName("PrimaryButton");
        pauseBtn_->setEnabled(false);

        btnRow->addWidget(startBtn_);
        btnRow->addWidget(prevBtn_);
        btnRow->addWidget(nextBtn_);
        btnRow->addWidget(playBtn_);
        btnRow->addWidget(pauseBtn_);
        btnRow->addWidget(finalBtn_);
        btnRow->addStretch();
        btnRow->addWidget(fitBtn_);
        ctrlLay->addLayout(btnRow);

        root->addWidget(ctrlCard);

        // Connections
        connect(playTimer_, &QTimer::timeout, this, [this]() {
            if (!session_->hasData()) {
                stopPlayback();
                return;
            }
            const int total = static_cast<int>(session_->compression().build_step_count);
            if (currentStep_ + 1 < total) {
                currentStep_++;
                renderCurrent();
            } else {
                stopPlayback();
            }
        });

        connect(startBtn_, &QPushButton::clicked, this, [this]() {
            stopPlayback();
            currentStep_ = 0;
            renderCurrent();
        });

        connect(prevBtn_, &QPushButton::clicked, this, [this]() {
            stopPlayback();
            if (currentStep_ > 0) {
                currentStep_--;
                renderCurrent();
            }
        });

        connect(nextBtn_, &QPushButton::clicked, this, [this]() {
            stopPlayback();
            if (session_->hasData() &&
                currentStep_ + 1 < static_cast<int>(session_->compression().build_step_count)) {
                currentStep_++;
                renderCurrent();
            }
        });

        connect(playBtn_, &QPushButton::clicked, this, [this]() {
            if (!session_->hasData()) return;
            const int total = static_cast<int>(session_->compression().build_step_count);
            if (total == 0) return;
            if (currentStep_ >= total - 1) currentStep_ = 0;
            renderCurrent();
            playTimer_->start();
            playBtn_->setEnabled(false);
            pauseBtn_->setEnabled(true);
        });

        connect(pauseBtn_, &QPushButton::clicked, this, &TreeVisualizerPage::stopPlayback);

        connect(finalBtn_, &QPushButton::clicked, this, [this]() {
            stopPlayback();
            if (!session_->hasData()) return;
            const int total = static_cast<int>(session_->compression().build_step_count);
            if (total > 0) {
                currentStep_ = total - 1;
                renderCurrent();
            }
        });

        connect(fitBtn_, &QPushButton::clicked, treeView_, &HuffmanTreeView::fitTree);

        connect(symbolCombo_, qOverload<int>(&QComboBox::currentIndexChanged),
                this, [this](int idx) {
                    if (updatingCombo_) return;
                    const int byteVal = symbolCombo_->itemData(idx).toInt();
                    session_->selectSymbol(byteVal);
                });

        connect(session_, &HuffmanSession::sessionUpdated, this, &TreeVisualizerPage::onSessionUpdated);
        connect(session_, &HuffmanSession::symbolHighlighted, this, &TreeVisualizerPage::onSymbolHighlighted);

        onSessionUpdated();
    }

private slots:
    void stopPlayback() {
        if (playTimer_->isActive()) playTimer_->stop();
        playBtn_->setEnabled(session_->hasData());
        pauseBtn_->setEnabled(false);
    }

    void onSessionUpdated() {
        stopPlayback();
        updatingCombo_ = true;
        symbolCombo_->clear();
        symbolCombo_->addItem("(None)", -1);

        if (session_->hasData()) {
            const auto& comp = session_->compression();
            for (size_t i = 0; i < comp.code_table_len; ++i) {
                const auto& e = comp.code_table[i];
                const QString label = QString("%1  (code: %2)")
                                          .arg(formatSymbolQString(e.symbol))
                                          .arg(QString::fromUtf8(e.code));
                symbolCombo_->addItem(label, static_cast<int>(e.symbol));
            }
            const int total = static_cast<int>(comp.build_step_count);
            currentStep_ = total > 0 ? (total - 1) : -1;
        } else {
            currentStep_ = -1;
        }
        updatingCombo_ = false;
        renderCurrent();
    }

    void onSymbolHighlighted(int byteVal) {
        updatingCombo_ = true;
        const int idx = symbolCombo_->findData(byteVal);
        if (idx >= 0) symbolCombo_->setCurrentIndex(idx);
        updatingCombo_ = false;

        if (session_->hasData() && byteVal >= 0) {
            const int total = static_cast<int>(session_->compression().build_step_count);
            if (total > 0) {
                stopPlayback();
                currentStep_ = total - 1;  // Jump to final tree so full path is visible
            }
        }
        renderCurrent();
    }

private:
    void renderCurrent() {
        if (!session_->hasData() || currentStep_ < 0) {
            stepCounterLbl_->setText("Step 0 / 0");
            explanationLbl_->setText("Compress text on the Text Input page to visualize the Huffman tree.");
            treeView_->clearView();
            startBtn_->setEnabled(false);
            prevBtn_->setEnabled(false);
            nextBtn_->setEnabled(false);
            playBtn_->setEnabled(false);
            finalBtn_->setEnabled(false);
            return;
        }

        const auto& comp = session_->compression();
        const int total = static_cast<int>(comp.build_step_count);
        if (currentStep_ >= total) currentStep_ = total - 1;

        stepCounterLbl_->setText(QString("Step %1 / %2").arg(currentStep_ + 1).arg(total));
        explanationLbl_->setText(QString::fromUtf8(comp.build_steps[currentStep_].explanation));
        treeView_->renderBuildStep(comp, currentStep_, session_->selectedSymbol());

        startBtn_->setEnabled(total > 0);
        prevBtn_->setEnabled(currentStep_ > 0);
        nextBtn_->setEnabled(currentStep_ + 1 < total);
        playBtn_->setEnabled(!playTimer_->isActive() && total > 0);
        finalBtn_->setEnabled(total > 0);
    }

    HuffmanSession* session_ = nullptr;
    HuffmanTreeView* treeView_ = nullptr;
    QComboBox* symbolCombo_ = nullptr;
    QLabel* stepCounterLbl_ = nullptr;
    QLabel* explanationLbl_ = nullptr;
    QPushButton* startBtn_ = nullptr;
    QPushButton* prevBtn_ = nullptr;
    QPushButton* nextBtn_ = nullptr;
    QPushButton* playBtn_ = nullptr;
    QPushButton* pauseBtn_ = nullptr;
    QPushButton* finalBtn_ = nullptr;
    QPushButton* fitBtn_ = nullptr;
    QTimer* playTimer_ = nullptr;

    int currentStep_ = -1;
    bool updatingCombo_ = false;
};

}  // namespace minihuff::ui

#endif  // MINI_HUFFMAN_UI_TREEVISUALIZERPAGE_H

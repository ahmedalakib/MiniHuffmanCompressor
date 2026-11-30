#include "MainWindow.h"

#include "CodeTablePage.h"
#include "ComparisonPage.h"
#include "DashboardPage.h"
#include "DecodingPage.h"
#include "EncodingPage.h"
#include "FrequencyPage.h"
#include "TextInputPage.h"
#include "TreeVisualizerPage.h"

#include <QGraphicsOpacityEffect>
#include <QHBoxLayout>
#include <QIcon>
#include <QPropertyAnimation>
#include <QStyle>
#include <QVBoxLayout>
#include <QWidget>

namespace minihuff::ui {

MainWindow::MainWindow(QWidget* parent)
    : QMainWindow(parent), session_(new HuffmanSession(this)) {
    setWindowTitle("Mini Huffman Compressor — Pure C11 Engine & Qt 6 Studio");
    setWindowIcon(QIcon(":/icons/app_icon.png"));
    resize(1260, 820);
    setMinimumSize(1020, 680);

    auto* central = new QWidget(this);
    central->setObjectName("CentralRoot");
    setCentralWidget(central);

    auto* mainLayout = new QHBoxLayout(central);
    mainLayout->setContentsMargins(0, 0, 0, 0);
    mainLayout->setSpacing(0);

    // Sidebar
    auto* sidebar = new QWidget(central);
    sidebar->setObjectName("Sidebar");
    sidebar->setFixedWidth(252);
    auto* sideLay = new QVBoxLayout(sidebar);
    sideLay->setContentsMargins(16, 22, 16, 20);
    sideLay->setSpacing(6);

    auto* brandTitle = new QLabel("Mini Huffman", sidebar);
    brandTitle->setObjectName("BrandTitle");
    auto* brandSub = new QLabel("C11 Engine • Qt 6 UI", sidebar);
    brandSub->setObjectName("BrandSubtitle");
    sideLay->addWidget(brandTitle);
    sideLay->addWidget(brandSub);
    sideLay->addSpacing(18);

    // Pages
    dashboardPage_ = new DashboardPage(session_, this);
    textInputPage_ = new TextInputPage(session_, this);
    frequencyPage_ = new FrequencyPage(session_, this);
    treePage_ = new TreeVisualizerPage(session_, this);
    codeTablePage_ = new CodeTablePage(session_, this);
    encodingPage_ = new EncodingPage(session_, this);
    decodingPage_ = new DecodingPage(session_, this);
    comparisonPage_ = new ComparisonPage(session_, this);

    stack_ = new QStackedWidget(central);
    stack_->addWidget(dashboardPage_);
    stack_->addWidget(textInputPage_);
    stack_->addWidget(frequencyPage_);
    stack_->addWidget(treePage_);
    stack_->addWidget(codeTablePage_);
    stack_->addWidget(encodingPage_);
    stack_->addWidget(decodingPage_);
    stack_->addWidget(comparisonPage_);

    auto addNav = [&](const QString& label, const QString& title, const QString& desc) {
        auto* btn = new QPushButton(label, sidebar);
        btn->setObjectName("NavButton");
        btn->setCursor(Qt::PointingHandCursor);
        const int idx = navItems_.size();
        navItems_.push_back({title, desc, btn});
        sideLay->addWidget(btn);
        connect(btn, &QPushButton::clicked, this, [this, idx]() { switchPage(idx); });
    };

    addNav("  Dashboard", "Dashboard", "Overview of compression runs, metrics, and recent activity");
    addNav("  Text Input", "Text Input", "Enter or load sample UTF-8/ASCII text to compress with the C11 engine");
    addNav("  Frequency Analysis", "Frequency Analysis", "Inspect unique symbols, byte frequencies, and distribution chart");
    addNav("  Huffman Tree", "Huffman Tree Visualization", "Step through min-priority queue merges and inspect prefix paths");
    addNav("  Code Table", "Huffman Code Table", "Examine generated binary codes and select paths to highlight");
    addNav("  Encoding", "Encoding Breakdown", "Observe how input bytes map to variable-length binary codes");
    addNav("  Decoding", "Decoding & Validation", "Trace bit-by-bit tree decoding and test invalid bitstream errors");
    addNav("  Results Comparison", "Results Comparison", "Verify lossless restoration, bit counts, ratio, and header overhead");
    sideLay->addStretch();

    auto* footerNote = new QLabel("Pure C11 Core + CMake", sidebar);
    footerNote->setObjectName("MutedText");
    sideLay->addWidget(footerNote);

    mainLayout->addWidget(sidebar);

    // Content Area
    auto* rightPane = new QWidget(central);
    auto* rightLay = new QVBoxLayout(rightPane);
    rightLay->setContentsMargins(0, 0, 0, 0);
    rightLay->setSpacing(0);

    auto* topHeader = new QWidget(rightPane);
    topHeader->setObjectName("TopHeader");
    topHeader->setFixedHeight(74);
    auto* hdrLay = new QHBoxLayout(topHeader);
    hdrLay->setContentsMargins(24, 12, 24, 12);

    auto* titleCol = new QVBoxLayout();
    titleCol->setSpacing(2);
    pageTitle_ = new QLabel("Dashboard", topHeader);
    pageTitle_->setObjectName("PageTitle");
    pageDesc_ = new QLabel("", topHeader);
    pageDesc_->setObjectName("PageDesc");
    titleCol->addWidget(pageTitle_);
    titleCol->addWidget(pageDesc_);

    statusPill_ = new QLabel("● C11 Engine Ready", topHeader);
    statusPill_->setObjectName("StatusPill");

    hdrLay->addLayout(titleCol, 1);
    hdrLay->addWidget(statusPill_);

    rightLay->addWidget(topHeader);
    rightLay->addWidget(stack_, 1);
    mainLayout->addWidget(rightPane, 1);

    // Cross-page signals
    connect(dashboardPage_, &DashboardPage::navigateToTextInput, this, [this]() { switchPage(1); });
    connect(dashboardPage_, &DashboardPage::navigateToTree, this, [this]() { switchPage(3); });
    connect(textInputPage_, &TextInputPage::compressionSucceeded, this, [this]() {
        statusPill_->setText(
            QString("● Compressed (%1 bits)")
                .arg(session_->compression().encoded_payload_bits));
        switchPage(2);  // Advance to Frequency Analysis after compression
    });
    connect(codeTablePage_, &CodeTablePage::navigateToTree, this, [this]() { switchPage(3); });

    switchPage(0);
}

void MainWindow::switchPage(int index) {
    if (index < 0 || index >= navItems_.size()) return;
    stack_->setCurrentIndex(index);
    pageTitle_->setText(navItems_[index].title);
    pageDesc_->setText(navItems_[index].description);

    for (int i = 0; i < navItems_.size(); ++i) {
        auto* btn = navItems_[i].button;
        btn->setProperty("active", i == index);
        btn->style()->unpolish(btn);
        btn->style()->polish(btn);
    }

    // Subtle fade-in transition on the active page (skip pages containing QGraphicsView to avoid nested painter conflicts)
    QWidget* current = stack_->currentWidget();
    if (current && current != treePage_) {
        if (current->graphicsEffect()) {
            current->setGraphicsEffect(nullptr);
        }
        auto* effect = new QGraphicsOpacityEffect(current);
        current->setGraphicsEffect(effect);
        auto* anim = new QPropertyAnimation(effect, "opacity", current);
        anim->setDuration(150);
        anim->setStartValue(0.75);
        anim->setEndValue(1.0);
        connect(anim, &QPropertyAnimation::finished, current, [current, effect]() {
            if (current->graphicsEffect() == effect) {
                current->setGraphicsEffect(nullptr);
            }
        });
        anim->start(QAbstractAnimation::DeleteWhenStopped);
    }
}

}  // namespace minihuff::ui

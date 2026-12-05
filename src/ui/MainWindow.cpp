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
#include <QKeySequence>
#include <QPixmap>
#include <QPropertyAnimation>
#include <QShortcut>
#include <QStyle>
#include <QVBoxLayout>
#include <QWidget>

namespace minihuff::ui {

MainWindow::MainWindow(QWidget* parent)
    : QMainWindow(parent), session_(new HuffmanSession(this)) {
    setWindowTitle("Mini Huffman Compressor - C11 Studio");
    setWindowIcon(QIcon(":/icons/app_icon.png"));
    resize(1320, 860);
    setMinimumSize(1080, 700);

    auto* central = new QWidget(this);
    central->setObjectName("CentralRoot");
    setCentralWidget(central);

    auto* outerLayout = new QVBoxLayout(central);
    outerLayout->setContentsMargins(0, 0, 0, 0);
    outerLayout->setSpacing(0);

    auto* topAccentBar = new QWidget(central);
    topAccentBar->setObjectName("TopAccentBar");
    topAccentBar->setFixedHeight(3);
    outerLayout->addWidget(topAccentBar);

    auto* mainLayout = new QHBoxLayout();
    mainLayout->setContentsMargins(0, 0, 0, 0);
    mainLayout->setSpacing(0);
    outerLayout->addLayout(mainLayout, 1);

    // Sidebar
    auto* sidebar = new QWidget(central);
    sidebar->setObjectName("Sidebar");
    sidebar->setFixedWidth(232);
    auto* sideLay = new QVBoxLayout(sidebar);
    sideLay->setContentsMargins(14, 18, 14, 18);
    sideLay->setSpacing(5);

    auto* brandRow = new QHBoxLayout();
    brandRow->setSpacing(10);
    auto* brandIcon = new QLabel(sidebar);
    brandIcon->setFixedSize(34, 34);
    brandIcon->setPixmap(
        QPixmap(":/icons/app_icon.png").scaled(34, 34, Qt::KeepAspectRatio, Qt::SmoothTransformation));
    auto* brandTextCol = new QVBoxLayout();
    brandTextCol->setSpacing(1);
    auto* brandTitle = new QLabel("Mini Huffman", sidebar);
    brandTitle->setObjectName("BrandTitle");
    auto* brandSub = new QLabel("Lossless compression studio", sidebar);
    brandSub->setObjectName("BrandSubtitle");
    brandTextCol->addWidget(brandTitle);
    brandTextCol->addWidget(brandSub);
    brandRow->addWidget(brandIcon);
    brandRow->addLayout(brandTextCol, 1);
    sideLay->addLayout(brandRow);
    sideLay->addSpacing(16);

    auto addSectionLabel = [&](const QString& text) {
        auto* label = new QLabel(text, sidebar);
        label->setObjectName("NavSectionLabel");
        sideLay->addWidget(label);
        sideLay->addSpacing(2);
    };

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

    addSectionLabel("WORKSPACE");
    addNav("  Dashboard", "Dashboard", "Compression activity and live workspace metrics");
    addNav("  Text Input", "Text Input", "Enter or load UTF-8/ASCII text for the C11 engine");
    addNav("  Frequency Analysis", "Frequency Analysis", "Inspect symbol distribution and probability");
    addSectionLabel("ANALYSIS");
    addNav("  Huffman Tree", "Huffman Tree Visualization", "Step through heap merges and prefix paths");
    addNav("  Code Table", "Huffman Code Table", "Review generated codes and symbol mappings");
    addNav("  Encoding", "Encoding Breakdown", "Trace input bytes through variable-length codes");
    addNav("  Decoding", "Decoding & Validation", "Test bitstreams and inspect root-to-leaf traces");
    addNav("  Results Comparison", "Results Comparison", "Verify byte-for-byte output and compression savings");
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
    topHeader->setFixedHeight(68);
    auto* hdrLay = new QHBoxLayout(topHeader);
    hdrLay->setContentsMargins(22, 9, 22, 9);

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
        switchPage(2);  // Advance to Frequency Analysis after compression
        statusPill_->setText(
            QString("● Compressed (%1 bits)")
                .arg(session_->compression().encoded_payload_bits));
    });
    connect(codeTablePage_, &CodeTablePage::navigateToTree, this, [this]() { switchPage(3); });

    // Keyboard shortcuts Ctrl+1 .. Ctrl+8 for page navigation
    for (int i = 0; i < navItems_.size() && i < 8; ++i) {
        auto* sc = new QShortcut(QKeySequence(QString("Ctrl+%1").arg(i + 1)), this);
        connect(sc, &QShortcut::activated, this, [this, i]() { switchPage(i); });
    }

    switchPage(0);
}

void MainWindow::switchPage(int index) {
    if (index < 0 || index >= navItems_.size()) return;
    stack_->setCurrentIndex(index);
    pageTitle_->setText(navItems_[index].title);
    pageDesc_->setText("Workspace / " + navItems_[index].description);

    if (!session_->hasData()) {
        statusPill_->setText("● C11 Engine Ready");
    } else {
        statusPill_->setText(
            QString("● Session Ready (%1 bytes)")
                .arg(session_->cumulativeInputBytes()));
    }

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

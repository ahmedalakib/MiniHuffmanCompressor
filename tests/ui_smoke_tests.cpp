#include "../src/ui/MainWindow.h"
#include "../src/ui/TextInputPage.h"

#include <QApplication>
#include <QClipboard>
#include <QDir>
#include <QFile>
#include <QGraphicsView>
#include <QLabel>
#include <QPlainTextEdit>
#include <QPushButton>
#include <QStackedWidget>
#include <QTableWidget>
#include <QtTest/QtTest>

namespace {

QPushButton* findButtonByText(QWidget* root, const QString& text) {
    const auto buttons = root->findChildren<QPushButton*>();
    for (QPushButton* btn : buttons) {
        if (btn->text().trimmed() == text.trimmed()) {
            return btn;
        }
    }
    return nullptr;
}

}  // namespace

class UiSmokeTests : public QObject {
    Q_OBJECT
private slots:
    void initTestCase() {
        QFile qssFile(":/styles/dark_theme.qss");
        QVERIFY2(qssFile.open(QIODevice::ReadOnly | QIODevice::Text),
                 "Failed to load :/styles/dark_theme.qss from resources.qrc");
        qApp->setStyleSheet(QString::fromUtf8(qssFile.readAll()));
        QVERIFY(!qApp->styleSheet().isEmpty());
    }

    void testEndToEndWorkflow() {
        minihuff::ui::MainWindow win;
        win.show();
        QVERIFY(QTest::qWaitForWindowExposed(&win));

        auto* stack = win.findChild<QStackedWidget*>();
        QVERIFY(stack != nullptr);
        QCOMPARE(stack->count(), 8);

        // 1. Dashboard -> Open Text Input
        QPushButton* openInputBtn = findButtonByText(&win, "Open Text Input");
        QVERIFY(openInputBtn != nullptr);
        QTest::mouseClick(openInputBtn, Qt::LeftButton);
        QCOMPARE(stack->currentIndex(), 1);

        // 2. Load Sample Text -> Compress Text
        QPushButton* sampleBtn = findButtonByText(&win, "Load Sample Text");
        QPushButton* compressBtn = findButtonByText(&win, "Compress Text");
        QVERIFY(sampleBtn != nullptr && compressBtn != nullptr);
        QTest::mouseClick(sampleBtn, Qt::LeftButton);
        QTest::mouseClick(compressBtn, Qt::LeftButton);

        // Should navigate to Frequency Analysis (index 2)
        QCOMPARE(stack->currentIndex(), 2);
        auto freqTables = stack->widget(2)->findChildren<QTableWidget*>();
        QVERIFY(!freqTables.isEmpty());
        QVERIFY(freqTables.first()->rowCount() > 5);

        // 3. Code Table -> Select first row -> Highlight Path in Tree
        QPushButton* codeNav = findButtonByText(&win, "Code Table");
        QVERIFY(codeNav != nullptr);
        QTest::mouseClick(codeNav, Qt::LeftButton);
        QCOMPARE(stack->currentIndex(), 4);

        auto* codeTable = stack->widget(4)->findChild<QTableWidget*>();
        QVERIFY(codeTable != nullptr);
        QVERIFY(codeTable->rowCount() > 5);
        codeTable->selectRow(0);
        QTest::qWait(50);

        QPushButton* hlBtn = findButtonByText(stack->widget(4), "Highlight Selected Path in Tree");
        QVERIFY(hlBtn != nullptr && hlBtn->isEnabled());
        QTest::mouseClick(hlBtn, Qt::LeftButton);
        QCOMPARE(stack->currentIndex(), 3);

        // 4. Tree Visualizer -> Step through Start / Next / Previous / Final Tree
        auto* treeView = stack->widget(3)->findChild<QGraphicsView*>();
        QVERIFY(treeView != nullptr);
        QVERIFY(!treeView->scene()->items().isEmpty());

        QPushButton* startBtn = findButtonByText(stack->widget(3), "Start");
        QPushButton* nextBtn = findButtonByText(stack->widget(3), "Next");
        QPushButton* prevBtn = findButtonByText(stack->widget(3), "Previous");
        QPushButton* finalBtn = findButtonByText(stack->widget(3), "Final Tree");
        QVERIFY(startBtn && nextBtn && prevBtn && finalBtn);

        QTest::mouseClick(startBtn, Qt::LeftButton);
        QVERIFY(nextBtn->isEnabled());
        QTest::mouseClick(nextBtn, Qt::LeftButton);
        QVERIFY(prevBtn->isEnabled());
        QTest::mouseClick(prevBtn, Qt::LeftButton);
        QTest::mouseClick(finalBtn, Qt::LeftButton);
        QVERIFY(!treeView->scene()->items().isEmpty());

        // 5. Encoding Page
        QPushButton* encNav = findButtonByText(&win, "Encoding");
        QVERIFY(encNav != nullptr);
        QTest::mouseClick(encNav, Qt::LeftButton);
        QCOMPARE(stack->currentIndex(), 5);
        auto* encTable = stack->widget(5)->findChild<QTableWidget*>();
        QVERIFY(encTable != nullptr && encTable->rowCount() > 10);

        // 6. Decoding Page -> Test Invalid Bitstream -> Load Current Compressed Bits
        QPushButton* decNav = findButtonByText(&win, "Decoding");
        QVERIFY(decNav != nullptr);
        QTest::mouseClick(decNav, Qt::LeftButton);
        QCOMPARE(stack->currentIndex(), 6);

        QPushButton* invalidBtn = findButtonByText(stack->widget(6), "Test Invalid Bitstream");
        QPushButton* restoreBtn = findButtonByText(stack->widget(6), "Load Current Compressed Bits");
        QVERIFY(invalidBtn && restoreBtn);

        QTest::mouseClick(invalidBtn, Qt::LeftButton);
        auto* decTrace = stack->widget(6)->findChild<QTableWidget*>();
        QVERIFY(decTrace != nullptr);
        QCOMPARE(decTrace->rowCount(), 0);  // Invalid bitstream rejected

        QTest::mouseClick(restoreBtn, Qt::LeftButton);
        QVERIFY(decTrace->rowCount() > 10);

        // 7. Results Comparison Page
        QPushButton* compNav = findButtonByText(&win, "Results Comparison");
        QVERIFY(compNav != nullptr);
        QTest::mouseClick(compNav, Qt::LeftButton);
        QCOMPARE(stack->currentIndex(), 7);

        bool foundExactMatch = false;
        for (QLabel* lbl : stack->widget(7)->findChildren<QLabel*>()) {
            if (lbl->text().contains("100% Exact Byte-for-Byte Match")) {
                foundExactMatch = true;
                break;
            }
        }
        QVERIFY(foundExactMatch);

        if (qEnvironmentVariableIntValue("HUFFMAN_SAVE_SCREENSHOTS") == 1) {
            const QString shotDir = "D:/HuffmanZip/docs/screenshots";
            QDir().mkpath(shotDir);
            const QStringList pageNames = {
                "Dashboard", "Text Input", "Frequency Analysis", "Huffman Tree",
                "Code Table", "Encoding", "Decoding", "Results Comparison"
            };
            for (int i = 0; i < pageNames.size(); ++i) {
                QPushButton* b = findButtonByText(&win, pageNames[i]);
                if (b) QTest::mouseClick(b, Qt::LeftButton);
                QTest::qWait(220);
                win.grab().save(shotDir + "/" + QString::number(i + 1) + "_" +
                                pageNames[i].toLower().replace(' ', '_') + ".png");
            }
        }
    }

    void testLoadTextFileAndReport() {
        minihuff::ui::MainWindow win;
        win.show();
        QVERIFY(QTest::qWaitForWindowExposed(&win));

        auto* stack = win.findChild<QStackedWidget*>();
        QVERIFY(stack != nullptr);

        QPushButton* openInputBtn = findButtonByText(&win, "Open Text Input");
        QVERIFY(openInputBtn != nullptr);
        QTest::mouseClick(openInputBtn, Qt::LeftButton);
        QCOMPARE(stack->currentIndex(), 1);

        auto* textPage = qobject_cast<minihuff::ui::TextInputPage*>(stack->widget(1));
        QVERIFY(textPage != nullptr);
        QString err;
        QVERIFY2(textPage->loadTextFile("D:/HuffmanZip/samples/sample_input.txt", &err),
                 qPrintable(err));

        QPushButton* compressBtn = findButtonByText(textPage, "Compress Text");
        QVERIFY(compressBtn != nullptr);
        QTest::mouseClick(compressBtn, Qt::LeftButton);

        QPushButton* compNav = findButtonByText(&win, "Results Comparison");
        QVERIFY(compNav != nullptr);
        QTest::mouseClick(compNav, Qt::LeftButton);
        QCOMPARE(stack->currentIndex(), 7);

        bool foundPctRatio = false;
        for (QLabel* lbl : stack->widget(7)->findChildren<QLabel*>()) {
            if (lbl->text().contains("% of orig")) {
                foundPctRatio = true;
                break;
            }
        }
        QVERIFY(foundPctRatio);

        QPushButton* copyBtn = findButtonByText(stack->widget(7), "Copy Full Report");
        QVERIFY(copyBtn != nullptr && copyBtn->isEnabled());
        QTest::mouseClick(copyBtn, Qt::LeftButton);
        const QString clip = QApplication::clipboard()->text();
        QVERIFY(clip.contains("Original Data Size:"));
        QVERIFY(clip.contains("Compressed Data Size:"));
        QVERIFY(clip.contains("Compression Ratio:"));
    }
};

QTEST_MAIN(UiSmokeTests)
#include "ui_smoke_tests.moc"

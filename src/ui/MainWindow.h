#ifndef MINI_HUFFMAN_UI_MAINWINDOW_H
#define MINI_HUFFMAN_UI_MAINWINDOW_H

#include "HuffmanSession.h"

#include <QLabel>
#include <QMainWindow>
#include <QPushButton>
#include <QStackedWidget>
#include <QVector>

namespace minihuff::ui {

class DashboardPage;
class TextInputPage;
class FrequencyPage;
class TreeVisualizerPage;
class CodeTablePage;
class EncodingPage;
class DecodingPage;
class ComparisonPage;

class MainWindow : public QMainWindow {
    Q_OBJECT
public:
    explicit MainWindow(QWidget* parent = nullptr);

private slots:
    void switchPage(int index);

private:
    struct NavItem {
        QString title;
        QString description;
        QPushButton* button = nullptr;
    };

    HuffmanSession* session_ = nullptr;
    QLabel* pageTitle_ = nullptr;
    QLabel* pageDesc_ = nullptr;
    QLabel* statusPill_ = nullptr;
    QStackedWidget* stack_ = nullptr;
    QVector<NavItem> navItems_;

    DashboardPage* dashboardPage_ = nullptr;
    TextInputPage* textInputPage_ = nullptr;
    FrequencyPage* frequencyPage_ = nullptr;
    TreeVisualizerPage* treePage_ = nullptr;
    CodeTablePage* codeTablePage_ = nullptr;
    EncodingPage* encodingPage_ = nullptr;
    DecodingPage* decodingPage_ = nullptr;
    ComparisonPage* comparisonPage_ = nullptr;
};

}  // namespace minihuff::ui

#endif  // MINI_HUFFMAN_UI_MAINWINDOW_H

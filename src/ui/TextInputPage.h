#ifndef MINI_HUFFMAN_UI_TEXTINPUTPAGE_H
#define MINI_HUFFMAN_UI_TEXTINPUTPAGE_H

#include "HuffmanSession.h"

#include <QDragEnterEvent>
#include <QDropEvent>
#include <QFile>
#include <QFileDialog>
#include <QFileInfo>
#include <QHBoxLayout>
#include <QLabel>
#include <QMessageBox>
#include <QMimeData>
#include <QPlainTextEdit>
#include <QPushButton>
#include <QUrl>
#include <QVBoxLayout>
#include <QWidget>

namespace minihuff::ui {

class TextInputPage : public QWidget {
    Q_OBJECT
public:
    explicit TextInputPage(HuffmanSession* session, QWidget* parent = nullptr)
        : QWidget(parent), session_(session) {
        setAcceptDrops(true);
        auto* root = new QVBoxLayout(this);
        root->setContentsMargins(24, 20, 24, 24);
        root->setSpacing(16);

        auto* card = makeCard(this);
        auto* lay = new QVBoxLayout(card);
        lay->setContentsMargins(20, 18, 20, 18);
        lay->setSpacing(12);

        auto* headerRow = new QHBoxLayout();
        auto* title = new QLabel("Input Text (UTF-8 / ASCII Byte-Oriented Engine)", card);
        title->setObjectName("SectionTitle");
        counterLabel_ = new QLabel("0 characters | 0 UTF-8 bytes | 0 bits", card);
        counterLabel_->setStyleSheet("color: #14B8A6; font-weight: 600; font-size: 12px;");
        headerRow->addWidget(title);
        headerRow->addStretch();
        headerRow->addWidget(counterLabel_);
        lay->addLayout(headerRow);

        auto* infoNote = new QLabel(
            "Enter text directly, click 'Load Text File...' or drag and drop a .txt file. "
            "The C11 Huffman engine processes UTF-8 input at the byte level (0–255).",
            card);
        infoNote->setObjectName("MutedText");
        infoNote->setWordWrap(true);
        lay->addWidget(infoNote);

        sourceFileLabel_ = new QLabel("Input source: Manual text", card);
        sourceFileLabel_->setStyleSheet("color: #94A3B8; font-size: 12px; font-weight: 500;");
        lay->addWidget(sourceFileLabel_);

        editor_ = new QPlainTextEdit(card);
        editor_->setPlaceholderText("Type, paste text, or drop a text file here to compress using Huffman Coding...");
        editor_->setFont(QFont("Consolas", 11));
        editor_->setMinimumHeight(260);
        lay->addWidget(editor_, 1);

        validationLabel_ = new QLabel("", card);
        validationLabel_->setWordWrap(true);
        validationLabel_->setVisible(false);
        lay->addWidget(validationLabel_);

        auto* btnRow = new QHBoxLayout();
        auto* fileBtn = new QPushButton("Load Text File...", card);
        fileBtn->setObjectName("SecondaryButton");
        auto* sampleBtn = new QPushButton("Load Sample Text", card);
        sampleBtn->setObjectName("SecondaryButton");
        auto* clearBtn = new QPushButton("Clear", card);
        clearBtn->setObjectName("SecondaryButton");
        compressBtn_ = new QPushButton("Compress Text", card);
        compressBtn_->setObjectName("PrimaryButton");

        btnRow->addWidget(fileBtn);
        btnRow->addWidget(sampleBtn);
        btnRow->addWidget(clearBtn);
        btnRow->addStretch();
        btnRow->addWidget(compressBtn_);
        lay->addLayout(btnRow);

        root->addWidget(card, 1);

        connect(editor_, &QPlainTextEdit::textChanged, this, &TextInputPage::updateCounter);

        connect(fileBtn, &QPushButton::clicked, this, &TextInputPage::onLoadFileClicked);

        connect(sampleBtn, &QPushButton::clicked, this, [this]() {
            static const QStringList samples = {
                "Huffman coding is a greedy lossless data compression algorithm! "
                "Frequent characters receive shorter prefix-free binary codes, while rare characters receive longer codes.",
                "ABRACADABRA! MISSISSIPPI RIVER!",
                "AAAAABBBBBCCCCDDDEEF",
                "Mini Huffman Compressor: Pure C11 engine + Qt 6 visualization.\nLine 2 with tabs\tand punctuation?!"
            };
            editor_->setPlainText(samples[sampleIndex_ % samples.size()]);
            sourceFileLabel_->setText("Input source: Built-in sample text");
            sampleIndex_++;
        });

        connect(clearBtn, &QPushButton::clicked, this, [this]() {
            editor_->clear();
            sourceFileLabel_->setText("Input source: Manual text");
            validationLabel_->setVisible(false);
        });

        connect(compressBtn_, &QPushButton::clicked, this, &TextInputPage::onCompressClicked);

        updateCounter();
    }

    void setTextAndCompress(const QString& text) {
        editor_->setPlainText(text);
        sourceFileLabel_->setText("Input source: Manual text");
        onCompressClicked();
    }

    bool loadTextFile(const QString& filePath, QString* errorOut = nullptr) {
        QFile file(filePath);
        if (!file.open(QIODevice::ReadOnly | QIODevice::Text)) {
            const QString msg = QString("Could not open file '%1': %2")
                                    .arg(filePath, file.errorString());
            if (errorOut) *errorOut = msg;
            validationLabel_->setText(msg);
            validationLabel_->setStyleSheet("color: #F87171; font-weight: 600;");
            validationLabel_->setVisible(true);
            return false;
        }

        const QByteArray raw = file.readAll();
        const QString content = QString::fromUtf8(raw);
        const QFileInfo info(filePath);

        editor_->setPlainText(content);
        sourceFileLabel_->setText(
            QString("Input source: %1 (%2 bytes)")
                .arg(info.fileName())
                .arg(raw.size()));
        validationLabel_->setText(
            QString("Loaded '%1' (%2 bytes). Click 'Compress Text' to run Huffman compression.")
                .arg(info.fileName())
                .arg(raw.size()));
        validationLabel_->setStyleSheet("color: #14B8A6; font-weight: 500;");
        validationLabel_->setVisible(true);
        return true;
    }

protected:
    void dragEnterEvent(QDragEnterEvent* event) override {
        if (event->mimeData()->hasUrls() && !event->mimeData()->urls().isEmpty()) {
            event->acceptProposedAction();
            return;
        }
        QWidget::dragEnterEvent(event);
    }

    void dropEvent(QDropEvent* event) override {
        const auto urls = event->mimeData()->urls();
        if (!urls.isEmpty()) {
            const QString localPath = urls.first().toLocalFile();
            if (!localPath.isEmpty()) {
                loadTextFile(localPath);
                event->acceptProposedAction();
                return;
            }
        }
        QWidget::dropEvent(event);
    }

signals:
    void compressionSucceeded();

private slots:
    void onLoadFileClicked() {
        const QString filePath = QFileDialog::getOpenFileName(
            this,
            "Open Text File",
            QString(),
            "Text Files (*.txt *.md *.csv *.log *.c *.cpp *.h *.json);;All Files (*.*)");
        if (filePath.isEmpty()) {
            return;
        }
        QString err;
        if (!loadTextFile(filePath, &err)) {
            QMessageBox::warning(this, "File Load Error", err);
        }
    }

    void updateCounter() {
        const QString text = editor_->toPlainText();
        const int chars = text.size();
        const int bytes = text.toUtf8().size();
        counterLabel_->setText(
            QString("%1 characters | %2 bytes | %3 bits").arg(chars).arg(bytes).arg(bytes * 8));
    }

    void onCompressClicked() {
        const QString text = editor_->toPlainText();
        if (text.isEmpty()) {
            const auto ans = QMessageBox::question(
                this,
                "Empty Input Detected",
                "The text editor is empty (0 bytes).\n\n"
                "Do you want to test compressing an empty input (0 bits), or cancel to enter text?",
                QMessageBox::Yes | QMessageBox::Cancel,
                QMessageBox::Cancel);
            if (ans != QMessageBox::Yes) {
                validationLabel_->setText("Please enter text or click 'Load Sample Text' before compressing.");
                validationLabel_->setStyleSheet("color: #F59E0B; font-weight: 500;");
                validationLabel_->setVisible(true);
                return;
            }
        }

        QString err;
        if (!session_->compressUtf8Text(text, err)) {
            validationLabel_->setText("Compression error: " + err);
            validationLabel_->setStyleSheet("color: #F87171; font-weight: 600;");
            validationLabel_->setVisible(true);
            QMessageBox::critical(this, "Compression Failed", err);
            return;
        }

        const auto& c = session_->compression();
        validationLabel_->setText(
            QString("Compressed %1 bytes (%2 bits) into %3 payload bits (%4 unique symbols). "
                    "Round-trip decoding verified!")
                .arg(c.input_byte_count)
                .arg(c.original_size_bits)
                .arg(c.encoded_payload_bits)
                .arg(c.unique_symbol_count));
        validationLabel_->setStyleSheet("color: #14B8A6; font-weight: 600;");
        validationLabel_->setVisible(true);

        emit compressionSucceeded();
    }

private:
    HuffmanSession* session_ = nullptr;
    QPlainTextEdit* editor_ = nullptr;
    QLabel* counterLabel_ = nullptr;
    QLabel* sourceFileLabel_ = nullptr;
    QLabel* validationLabel_ = nullptr;
    QPushButton* compressBtn_ = nullptr;
    int sampleIndex_ = 0;
};

}  // namespace minihuff::ui

#endif  // MINI_HUFFMAN_UI_TEXTINPUTPAGE_H

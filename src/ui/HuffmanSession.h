#ifndef MINI_HUFFMAN_UI_SESSION_H
#define MINI_HUFFMAN_UI_SESSION_H

#include "../engine/huffman.h"

#include <QByteArray>
#include <QDateTime>
#include <QFrame>
#include <QObject>
#include <QString>
#include <QVector>
#include <cstring>

namespace minihuff::ui {

struct ActivityEntry {
    QDateTime timestamp;
    QString preview;
    size_t originalBits = 0;
    size_t encodedBits = 0;
    double ratio = 0.0;
    bool verified = false;
};

inline QFrame* makeCard(QWidget* parent = nullptr) {
    auto* f = new QFrame(parent);
    f->setObjectName("Card");
    return f;
}

inline QString formatSymbolQString(uint8_t byteVal) {
    char buf[48];
    huff_format_byte_label(byteVal, buf, sizeof(buf));
    return QString::fromUtf8(buf);
}

/**
 * @brief Owns the current compression and decoding state from the C11 engine
 *        and coordinates updates across all application pages.
 */
class HuffmanSession : public QObject {
    Q_OBJECT
public:
    explicit HuffmanSession(QObject* parent = nullptr) : QObject(parent) {
        std::memset(&comp_, 0, sizeof(comp_));
        std::memset(&dec_, 0, sizeof(dec_));
    }

    ~HuffmanSession() override {
        huff_decode_result_free(&dec_);
        huff_compression_result_free(&comp_);
    }

    bool compressUtf8Text(const QString& text, QString& outError) {
        QByteArray bytes = text.toUtf8();
        HuffCompressionResult newComp;
        const uint8_t* ptr = bytes.isEmpty()
                                 ? reinterpret_cast<const uint8_t*>("")
                                 : reinterpret_cast<const uint8_t*>(bytes.constData());

        HuffStatus st = huff_compress_buffer(ptr, static_cast<size_t>(bytes.size()), &newComp);
        if (st != HUFF_OK) {
            outError = QString::fromUtf8(newComp.error_message);
            huff_compression_result_free(&newComp);
            return false;
        }

        // Automatically decode to populate decoding & comparison views as well
        HuffDecodeResult newDec;
        HuffStatus dst = huff_decode_bitstring(newComp.tree_root,
                                               newComp.bitstring,
                                               newComp.encoded_bit_count,
                                               &newDec);
        if (dst != HUFF_OK) {
            outError = QString::fromUtf8(newDec.error_message);
            huff_decode_result_free(&newDec);
            huff_compression_result_free(&newComp);
            return false;
        }

        huff_decode_result_free(&dec_);
        huff_compression_result_free(&comp_);
        comp_ = newComp;
        dec_ = newDec;
        originalInputBytes_ = bytes;
        hasData_ = true;
        selectedSymbol_ = -1;

        totalOperations_++;
        cumulativeInputBytes_ += comp_.input_byte_count;
        cumulativeEncodedBits_ += comp_.encoded_payload_bits;

        ActivityEntry entry;
        entry.timestamp = QDateTime::currentDateTime();
        QString cleanPreview = text;
        cleanPreview.replace('\n', ' ');
        entry.preview = cleanPreview.isEmpty() ? "(empty input)"
                        : (cleanPreview.size() > 36 ? cleanPreview.left(36) + "..." : cleanPreview);
        entry.originalBits = comp_.original_size_bits;
        entry.encodedBits = comp_.encoded_payload_bits;
        entry.ratio = comp_.compression_ratio;
        entry.verified = (dec_.decoded_len == static_cast<size_t>(bytes.size())) &&
                         (bytes.isEmpty() ||
                          std::memcmp(dec_.decoded_bytes, bytes.constData(), dec_.decoded_len) == 0);
        history_.prepend(entry);

        emit sessionUpdated();
        return true;
    }

    bool decodeCustomBitstring(const QString& bitStr, QString& outError) {
        if (!hasData_) {
            outError = "Compress some text first so a Huffman tree exists.";
            return false;
        }
        const QByteArray ascii = bitStr.toUtf8();
        HuffDecodeResult newDec;
        HuffStatus dst = huff_decode_bitstring(comp_.tree_root,
                                               ascii.constData(),
                                               static_cast<size_t>(ascii.size()),
                                               &newDec);
        huff_decode_result_free(&dec_);
        dec_ = newDec;

        if (dst != HUFF_OK) {
            outError = QString::fromUtf8(dec_.error_message);
            emit decodingUpdated(false, outError);
            return false;
        }

        emit decodingUpdated(true, "Decoded successfully.");
        return true;
    }

    void selectSymbol(int byteVal) {
        selectedSymbol_ = byteVal;
        emit symbolHighlighted(byteVal);
    }

    bool hasData() const noexcept { return hasData_; }
    const HuffCompressionResult& compression() const noexcept { return comp_; }
    const HuffDecodeResult& decoding() const noexcept { return dec_; }
    const QByteArray& originalBytes() const noexcept { return originalInputBytes_; }
    QString originalText() const { return QString::fromUtf8(originalInputBytes_); }
    QString decodedText() const {
        if (dec_.status != HUFF_OK || !dec_.decoded_bytes) return QString();
        return QString::fromUtf8(reinterpret_cast<const char*>(dec_.decoded_bytes),
                                 static_cast<int>(dec_.decoded_len));
    }

    bool isVerifiedMatch() const noexcept {
        if (!hasData_ || dec_.status != HUFF_OK) return false;
        if (dec_.decoded_len != static_cast<size_t>(originalInputBytes_.size())) return false;
        if (dec_.decoded_len == 0) return true;
        return std::memcmp(dec_.decoded_bytes, originalInputBytes_.constData(), dec_.decoded_len) == 0;
    }

    int selectedSymbol() const noexcept { return selectedSymbol_; }
    int totalOperations() const noexcept { return totalOperations_; }
    size_t cumulativeInputBytes() const noexcept { return cumulativeInputBytes_; }
    size_t cumulativeEncodedBits() const noexcept { return cumulativeEncodedBits_; }
    const QVector<ActivityEntry>& history() const noexcept { return history_; }

signals:
    void sessionUpdated();
    void decodingUpdated(bool ok, const QString& message);
    void symbolHighlighted(int byteVal);

private:
    HuffCompressionResult comp_{};
    HuffDecodeResult dec_{};
    QByteArray originalInputBytes_;
    bool hasData_ = false;
    int selectedSymbol_ = -1;

    int totalOperations_ = 0;
    size_t cumulativeInputBytes_ = 0;
    size_t cumulativeEncodedBits_ = 0;
    QVector<ActivityEntry> history_;
};

}  // namespace minihuff::ui

#endif  // MINI_HUFFMAN_UI_SESSION_H

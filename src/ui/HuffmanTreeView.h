#ifndef MINI_HUFFMAN_UI_HUFFMANTREEVIEW_H
#define MINI_HUFFMAN_UI_HUFFMANTREEVIEW_H

#include "HuffmanSession.h"

#include <QGraphicsEllipseItem>
#include <QGraphicsScene>
#include <QGraphicsTextItem>
#include <QGraphicsView>
#include <QPainter>
#include <QPainterPath>
#include <QPen>
#include <QWheelEvent>
#include <algorithm>
#include <unordered_map>
#include <unordered_set>

namespace minihuff::ui {

/**
 * @brief QGraphicsView rendering the exact Huffman tree and build steps
 *        produced by the pure C11 engine.
 */
class HuffmanTreeView : public QGraphicsView {
    Q_OBJECT
public:
    explicit HuffmanTreeView(QWidget* parent = nullptr)
        : QGraphicsView(parent), scene_(new QGraphicsScene(this)) {
        setScene(scene_);
        setRenderHint(QPainter::Antialiasing, true);
        setRenderHint(QPainter::TextAntialiasing, true);
        setDragMode(QGraphicsView::ScrollHandDrag);
        setTransformationAnchor(QGraphicsView::AnchorUnderMouse);
        setBackgroundBrush(QColor("#0B0F19"));
        setStyleSheet("border: 1px solid #222D45; border-radius: 10px;");
        clearView();
    }

    void clearView() {
        scene_->clear();
        auto* txt = scene_->addText("Compress text on the Text Input page to visualize the Huffman tree.");
        txt->setDefaultTextColor(QColor("#94A3B8"));
        txt->setFont(QFont("Segoe UI", 11));
        scene_->setSceneRect(scene_->itemsBoundingRect().adjusted(-40, -40, 40, 40));
    }

    void fitTree() {
        if (scene_->items().isEmpty()) return;
        fitInView(scene_->sceneRect(), Qt::KeepAspectRatio);
        if (transform().m11() > 1.35) {
            resetTransform();
        }
    }

    void renderBuildStep(const HuffCompressionResult& comp,
                         int stepIndex,
                         int highlightedByte) {
        scene_->clear();
        if (comp.node_snapshot_count == 0 || comp.build_step_count == 0 ||
            stepIndex < 0 || static_cast<size_t>(stepIndex) >= comp.build_step_count) {
            clearView();
            return;
        }

        const HuffBuildStep& step = comp.build_steps[stepIndex];
        if (step.queue_len == 0) {
            auto* txt = scene_->addText(QString::fromUtf8(step.explanation));
            txt->setDefaultTextColor(QColor("#94A3B8"));
            txt->setFont(QFont("Segoe UI", 11));
            scene_->setSceneRect(scene_->itemsBoundingRect().adjusted(-40, -40, 40, 40));
            return;
        }

        // Collect node IDs along root-to-leaf path of `highlightedByte` when tree is complete
        std::unordered_set<int> pathNodes;
        std::unordered_set<int> pathEdgeChildren;
        const bool isComplete = (step.type == HUFF_STEP_COMPLETE);
        if (isComplete && highlightedByte >= 0 && step.queue_len == 1) {
            collectHighlightedPath(comp, step.queue_ids[0],
                                   static_cast<uint8_t>(highlightedByte),
                                   pathNodes, pathEdgeChildren);
        }

        std::unordered_map<int, double> widths;
        double totalWidth = 0.0;
        constexpr double kTreeGap = 32.0;

        for (size_t i = 0; i < step.queue_len; ++i) {
            totalWidth += computeWidth(comp, step.queue_ids[i], widths);
            if (i + 1 < step.queue_len) totalWidth += kTreeGap;
        }

        double cursorX = -totalWidth / 2.0;
        for (size_t i = 0; i < step.queue_len; ++i) {
            const int rootId = step.queue_ids[i];
            const double w = widths[rootId];
            drawSubtree(comp, rootId, cursorX + w / 2.0, 0.0, widths, step,
                        isComplete, pathNodes, pathEdgeChildren);
            cursorX += w + kTreeGap;
        }

        scene_->setSceneRect(scene_->itemsBoundingRect().adjusted(-40, -40, 40, 60));
        fitTree();
    }

protected:
    void wheelEvent(QWheelEvent* event) override {
        constexpr double factor = 1.15;
        if (event->angleDelta().y() > 0) {
            scale(factor, factor);
        } else {
            scale(1.0 / factor, 1.0 / factor);
        }
    }

private:
    static constexpr double kNodeW = 68.0;
    static constexpr double kNodeH = 48.0;
    static constexpr double kHGap = 14.0;
    static constexpr double kVStep = 88.0;

    bool collectHighlightedPath(const HuffCompressionResult& comp,
                                int nodeId,
                                uint8_t targetByte,
                                std::unordered_set<int>& pathNodes,
                                std::unordered_set<int>& pathChildren) const {
        if (nodeId < 0 || static_cast<size_t>(nodeId) >= comp.node_snapshot_count) return false;
        const HuffNodeSnapshot& node = comp.node_snapshots[nodeId];
        if (node.is_leaf) {
            if (node.symbol == targetByte) {
                pathNodes.insert(nodeId);
                return true;
            }
            return false;
        }
        if (collectHighlightedPath(comp, node.left_id, targetByte, pathNodes, pathChildren)) {
            pathNodes.insert(nodeId);
            pathChildren.insert(node.left_id);
            return true;
        }
        if (collectHighlightedPath(comp, node.right_id, targetByte, pathNodes, pathChildren)) {
            pathNodes.insert(nodeId);
            pathChildren.insert(node.right_id);
            return true;
        }
        return false;
    }

    double computeWidth(const HuffCompressionResult& comp,
                        int nodeId,
                        std::unordered_map<int, double>& widths) const {
        if (nodeId < 0 || static_cast<size_t>(nodeId) >= comp.node_snapshot_count) return 0.0;
        const HuffNodeSnapshot& node = comp.node_snapshots[nodeId];
        if (node.is_leaf) {
            widths[nodeId] = kNodeW;
            return kNodeW;
        }
        const double lw = computeWidth(comp, node.left_id, widths);
        const double rw = computeWidth(comp, node.right_id, widths);
        const double total = std::max(kNodeW, lw + kHGap + rw);
        widths[nodeId] = total;
        return total;
    }

    void drawSubtree(const HuffCompressionResult& comp,
                     int nodeId,
                     double cx,
                     double cy,
                     const std::unordered_map<int, double>& widths,
                     const HuffBuildStep& step,
                     bool showCodes,
                     const std::unordered_set<int>& pathNodes,
                     const std::unordered_set<int>& pathChildren) {
        if (nodeId < 0 || static_cast<size_t>(nodeId) >= comp.node_snapshot_count) return;
        const HuffNodeSnapshot& node = comp.node_snapshots[nodeId];

        if (!node.is_leaf) {
            const double lw = node.left_id >= 0 ? widths.at(node.left_id) : 0.0;
            const double rw = node.right_id >= 0 ? widths.at(node.right_id) : 0.0;
            const double span = lw + kHGap + rw;
            const double leftX = cx - span / 2.0 + lw / 2.0;
            const double rightX = cx + span / 2.0 - rw / 2.0;
            const double childY = cy + kVStep;

            auto drawEdge = [&](int childId, double x2, const QString& bitLabel, const QColor& baseColor) {
                const bool onPath = (pathChildren.count(childId) > 0);
                const QColor edgeColor = onPath ? QColor("#14B8A6") : baseColor;
                const qreal penW = onPath ? 3.2 : 1.8;

                auto* line = scene_->addLine(cx, cy + kNodeH / 2.0, x2, childY - kNodeH / 2.0,
                                             QPen(edgeColor, penW));
                line->setZValue(onPath ? -1 : -2);

                const double mx = (cx + x2) / 2.0;
                const double my = (cy + kNodeH / 2.0 + childY - kNodeH / 2.0) / 2.0;

                auto* badge = scene_->addEllipse(mx - 10, my - 10, 20, 20,
                                                 QPen(edgeColor, onPath ? 2.0 : 1.2),
                                                 QBrush(onPath ? QColor("#0E2A2A") : QColor("#151C2C")));
                badge->setZValue(0);

                auto* lbl = scene_->addText(bitLabel);
                lbl->setDefaultTextColor(onPath ? QColor("#2DD4BF") : edgeColor);
                lbl->setFont(QFont("Segoe UI", 9, QFont::Bold));
                const QRectF br = lbl->boundingRect();
                lbl->setPos(mx - br.width() / 2.0, my - br.height() / 2.0);
                lbl->setZValue(1);
            };

            if (node.left_id >= 0) {
                drawEdge(node.left_id, leftX, "0", QColor("#8B5CF6"));
                drawSubtree(comp, node.left_id, leftX, childY, widths, step, showCodes, pathNodes, pathChildren);
            }
            if (node.right_id >= 0) {
                drawEdge(node.right_id, rightX, "1", QColor("#6366F1"));
                drawSubtree(comp, node.right_id, rightX, childY, widths, step, showCodes, pathNodes, pathChildren);
            }
        }

        const bool isSelectedPair = (step.first_selected_id == nodeId || step.second_selected_id == nodeId);
        const bool isMerged = (step.merged_id == nodeId);
        const bool isOnPath = (pathNodes.count(nodeId) > 0);

        QColor fill = node.is_leaf ? QColor("#1B2438") : QColor("#151C2C");
        QColor border = node.is_leaf ? QColor("#8B5CF6") : QColor("#334155");
        qreal borderW = 1.8;

        if (isOnPath) {
            fill = QColor("#0E2A2A");
            border = QColor("#14B8A6");
            borderW = 3.0;
        } else if (isSelectedPair) {
            fill = QColor("#2C2111");
            border = QColor("#F59E0B");
            borderW = 2.6;
        } else if (isMerged) {
            fill = (step.type == HUFF_STEP_COMPLETE) ? QColor("#0E2A2A") : QColor("#261B47");
            border = (step.type == HUFF_STEP_COMPLETE) ? QColor("#14B8A6") : QColor("#8B5CF6");
            borderW = 2.6;
        }

        const QRectF rect(cx - kNodeW / 2.0, cy - kNodeH / 2.0, kNodeW, kNodeH);
        QPainterPath boxPath;
        boxPath.addRoundedRect(rect, 10, 10);
        auto* box = scene_->addPath(boxPath, QPen(border, borderW), QBrush(fill));
        box->setZValue(2);

        if (node.is_leaf) {
            QString symText = formatSymbolQString(node.symbol);
            if (symText.startsWith("UTF-8 byte ")) symText = symText.mid(11);
            if (symText.contains(" (")) symText = symText.section(' ', 0, 0);

            auto* symItem = scene_->addText(symText);
            symItem->setDefaultTextColor(QColor("#F8FAFC"));
            symItem->setFont(QFont("Segoe UI", 9, QFont::Bold));
            const QRectF sr = symItem->boundingRect();
            symItem->setPos(cx - sr.width() / 2.0, cy - kNodeH / 2.0 + 3);
            symItem->setZValue(3);

            auto* freqItem = scene_->addText(QString::number(node.frequency));
            freqItem->setDefaultTextColor(QColor("#94A3B8"));
            freqItem->setFont(QFont("Segoe UI", 9));
            const QRectF fr = freqItem->boundingRect();
            freqItem->setPos(cx - fr.width() / 2.0, cy + 1);
            freqItem->setZValue(3);

            if (showCodes && node.code[0] != '\0') {
                auto* codeItem = scene_->addText(QString::fromUtf8(node.code));
                codeItem->setDefaultTextColor(isOnPath ? QColor("#2DD4BF") : QColor("#14B8A6"));
                codeItem->setFont(QFont("Consolas", 9, QFont::Bold));
                const QRectF cr = codeItem->boundingRect();
                codeItem->setPos(cx - cr.width() / 2.0, cy + kNodeH / 2.0 + 2);
                codeItem->setZValue(3);
            }
        } else {
            auto* freqItem = scene_->addText(QString::number(node.frequency));
            freqItem->setDefaultTextColor(QColor("#F8FAFC"));
            freqItem->setFont(QFont("Segoe UI", 11, QFont::Bold));
            const QRectF fr = freqItem->boundingRect();
            freqItem->setPos(cx - fr.width() / 2.0, cy - fr.height() / 2.0);
            freqItem->setZValue(3);
        }
    }

    QGraphicsScene* scene_ = nullptr;
};

}  // namespace minihuff::ui

#endif  // MINI_HUFFMAN_UI_HUFFMANTREEVIEW_H

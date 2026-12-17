#pragma once

#include <QLayout>
#include <QVector>

// Rangée de boutons qui passe à la ligne quand la place manque (cartes d'émulateurs aux nombreux boutons).
class FlowLayout : public QLayout {
public:
    explicit FlowLayout(int spacing = 6) : m_spacing(spacing) { setContentsMargins(0, 0, 0, 0); }
    ~FlowLayout() override;

    void addItem(QLayoutItem* item) override { m_items.append(item); }
    int count() const override { return int(m_items.size()); }
    QLayoutItem* itemAt(int i) const override { return m_items.value(i); }
    QLayoutItem* takeAt(int i) override { return i >= 0 && i < m_items.size() ? m_items.takeAt(i) : nullptr; }
    Qt::Orientations expandingDirections() const override { return {}; }
    bool hasHeightForWidth() const override { return true; }
    int heightForWidth(int width) const override { return arrange(QRect(0, 0, width, 0), false); }
    void setGeometry(const QRect& rect) override;
    QSize sizeHint() const override { return minimumSize(); }
    QSize minimumSize() const override;

private:
    int arrange(const QRect& rect, bool apply) const;
    QVector<QLayoutItem*> m_items;
    int m_spacing;
};

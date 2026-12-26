// SPDX-FileCopyrightText: 2026 Nikolay Kochulin <basiqueevangelist@yandex.ru>
//
// SPDX-License-Identifier: GPL-3.0-or-later

#include "image.hpp"
#include "common/constants.hpp"
#include "common/utils/math.hpp"
#include "serializer/imagedeserializer.hpp"
#include "serializer/imageserializer.hpp"
#include <QBuffer>
#include <QJsonObject>
#include <utility>

ImageItem::ImageItem()
{
    m_properties[Property::Type::Opacity] = Property{Common::maxItemOpacity, Property::Type::Opacity};
}

void ImageItem::draw(QPainter &painter, const QPointF &offset)
{
    painter.save();
    painter.setRenderHint(QPainter::SmoothPixmapTransform);
    painter.setOpacity(property(Property::Type::Opacity).value<qreal>() / Common::maxItemOpacity);
    drawItem(painter, offset);
    painter.restore();
}

void ImageItem::commitTransformation()
{
    const auto [scaleX, scaleY]{Common::Utils::Math::extractScale(m_transform)};
    const QTransform filtered{scaleX, 0, 0, scaleY, 0, 0};

    m_boundingBox = filtered.map(m_boundingBox).boundingRect();

    setDirty(true);
}

bool ImageItem::lockAspectRatioWhenResizing() const
{
    return true;
}

bool ImageItem::intersects(const QRectF &rect)
{
    return transformObj().inverted().mapRect(rect).intersects(m_boundingBox.normalized());
}

Item::FormType ImageItem::formType() const
{
    return Item::FormType::Image;
}

QJsonObject ImageItem::serialize(int zorder) const
{
    const ImageSerializer serialize(this);
    return serialize.serialize(zorder);
}

void ImageItem::deserialize(const QJsonObject &obj)
{
    ImageDeserializer deserializer(this);
    deserializer.deserialize(obj);
}

void ImageItem::drawItem(QPainter &painter, const QPointF &offset) const
{
    if (m_pixmap.isNull()) return;

    // Keep a screen-sized copy for large photographs. The source pixmap stays
    // untouched for saving and for zooming into the image.
    const QSizeF displayed = painter.deviceTransform().mapRect(m_boundingBox).size();
    const QSize sourceSize = m_pixmap.size();
    const qreal factor = qMin(1.0, qMax(displayed.width() / sourceSize.width(), displayed.height() / sourceSize.height()) * 1.25);
    const QSize targetSize(qMax(1, qRound(sourceSize.width() * factor)), qMax(1, qRound(sourceSize.height() * factor)));
    const QPixmap *source = &m_pixmap;
    if (factor < 0.9) {
        const qreal cachedRatio = m_displayPixmap.isNull() ? 0.0 : qreal(m_displayPixmap.width()) / sourceSize.width();
        if (cachedRatio < factor || cachedRatio > factor * 1.6) {
            m_displayPixmap = m_pixmap.scaled(targetSize, Qt::IgnoreAspectRatio, Qt::SmoothTransformation);
        }
        source = &m_displayPixmap;
    }
    painter.drawPixmap(m_boundingBox.translated(-offset), *source, source->rect());
}

const QPixmap &ImageItem::pixmap() const
{
    return m_pixmap;
}

void ImageItem::setPixmap(QPixmap pixmap, QString encodedPng)
{
    m_pixmap = std::move(pixmap);
    m_displayPixmap = {};
    m_serializedImageData = std::move(encodedPng);
}

const QString &ImageItem::serializedImageData() const
{
    if (m_serializedImageData.isEmpty() && !m_pixmap.isNull()) {
        QByteArray data;
        QBuffer buffer(&data);
        if (buffer.open(QIODevice::WriteOnly) && m_pixmap.save(&buffer, "PNG")) {
            m_serializedImageData = QString::fromLatin1(data.toBase64());
        }
    }
    return m_serializedImageData;
}

QSizeF ImageItem::pastedSize() const
{
    qreal width{static_cast<qreal>(m_pixmap.width())};
    qreal height{static_cast<qreal>(m_pixmap.height())};

    if (std::max(width, height) > Common::pastedImageBoxSize) {
        if (width > height) {
            height = height / width * Common::pastedImageBoxSize;
            width = Common::pastedImageBoxSize;
        } else {
            width = width / height * Common::pastedImageBoxSize;
            height = Common::pastedImageBoxSize;
        }
    }

    return QSizeF{width, height};
}

void ImageItem::setBox(QRectF box)
{
    m_boundingBox = box.normalized();
}

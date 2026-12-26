/*
 * SPDX-FileCopyrightText: 2026 Nikolay Kochulin <basiqueevangelist@yandex.ru>
 *
 * SPDX-License-Identifier: GPL-3.0-or-later
 */

#include "imageitemtest.hpp"
#include "drawy_autotest_helper.hpp"
#include "item/image.hpp"
#include "item/itemutils.hpp"
#include <QJsonObject>
#include <QImage>
#include <QPainter>
#include <QTest>

QTEST_MAIN(ImageItemTest)

using namespace Qt::Literals::StringLiterals;

ImageItemTest::ImageItemTest(QObject *parent)
    : QObject{parent}
{
}

void ImageItemTest::shouldHaveDefaultValues()
{
    const ImageItem i;
    QCOMPARE(i.formType(), Item::FormType::Image);
    QVERIFY(!i.id().isEmpty());
    QVERIFY(!i.locked());
    QVERIFY(i.lockAspectRatioWhenResizing());
}

void ImageItemTest::shouldSerializeDefaultValue()
{
    ImageItem f;
    // Need to have an known id
    f.setId("acff679ae3c14260b56ef00f1d354883"_ba);
    const QJsonObject obj = f.serialize(-1);
    const QJsonDocument doc(obj);
    const QByteArray ba = doc.toJson();
    AutoTestHelper::compareFile(u"/image/"_s, ba, u"defaultvalue"_s);
}

void ImageItemTest::shouldSerializeImage()
{
    ImageItem f;
    // Need to have an known id
    f.setId("acff679ae3c14260b56ef00f1d354883"_ba);
    QPixmap pixmap;
    pixmap.load(QLatin1StringView(DRAWY_GUI_DATA_DIR) + u"/image/testimage.png"_s);
    f.setPixmap(pixmap);
    const QJsonObject obj = f.serialize(-1);
    ImageItem restored;
    restored.deserialize(obj);
    QCOMPARE(restored.serialize(-1).value(u"image_data"_s), obj.value(u"image_data"_s));
    const QJsonDocument doc(obj);
    const QByteArray ba = doc.toJson();
    AutoTestHelper::compareFile(u"/image/"_s, ba, u"image"_s);
}

void ImageItemTest::shouldInvalidateSerializedImageAfterReplacement()
{
    ImageItem item;
    QImage red(32, 32, QImage::Format_ARGB32_Premultiplied);
    red.fill(Qt::red);
    item.setPixmap(QPixmap::fromImage(red));
    const QString first = item.serialize(-1).value(u"image_data"_s).toString();
    QVERIFY(!first.isEmpty());
    QCOMPARE(item.serialize(-1).value(u"image_data"_s).toString(), first);

    QImage blue(32, 32, QImage::Format_ARGB32_Premultiplied);
    blue.fill(Qt::blue);
    item.setPixmap(QPixmap::fromImage(blue));
    const QString second = item.serialize(-1).value(u"image_data"_s).toString();
    QVERIFY(second != first);
    QCOMPARE(QImage::fromData(QByteArray::fromBase64(second.toLatin1())).pixelColor(0, 0), QColor(Qt::blue));
}

void ImageItemTest::shouldSelectAndKeepPainterState()
{
    ImageItem image;
    QImage source(64, 64, QImage::Format_ARGB32_Premultiplied);
    source.fill(Qt::red);
    image.setPixmap(QPixmap::fromImage(source));
    image.setBox(QRectF(100, 100, -80, -60));

    QCOMPARE(image.normalizedBoundingBox(), QRectF(20, 40, 80, 60));
    QVERIFY(image.intersects(QRectF(30, 50, 5, 5)));
    QVERIFY(!image.intersects(QRectF(110, 110, 5, 5)));

    QImage target(120, 120, QImage::Format_ARGB32_Premultiplied);
    target.fill(Qt::transparent);
    QPainter painter(&target);
    painter.setOpacity(0.5);
    image.draw(painter, {});
    QCOMPARE(painter.opacity(), 0.5);
}

void ImageItemTest::shouldDuplicateWithoutResampling()
{
    auto image = std::make_shared<ImageItem>();
    QImage source(400, 200, QImage::Format_ARGB32_Premultiplied);
    source.fill(Qt::green);
    image->setPixmap(QPixmap::fromImage(source));
    image->setBox(QRectF(10, 20, 200, 100));

    const auto copy = std::dynamic_pointer_cast<ImageItem>(ItemUtils::duplicateItem(image));
    QVERIFY(copy);
    QVERIFY(copy->id() != image->id());
    QCOMPARE(copy->boundingBox(), image->boundingBox());
    QCOMPARE(copy->pixmap().size(), image->pixmap().size());
    QCOMPARE(copy->pixmap().cacheKey(), image->pixmap().cacheKey());
}

#include "moc_imageitemtest.cpp"

// SPDX-FileCopyrightText: 2026 Nikolay Kochulin <basiqueevangelist@yandex.ru>
//
// SPDX-License-Identifier: GPL-3.0-or-later

#include "mime/imagemimehandler.hpp"
#include "common/constants.hpp"
#include "context/applicationcontext.hpp"
#include "context/renderingcontext.hpp"
#include "item/image.hpp"
#include "item/item.hpp"
#include <QMimeData>
#include <QImage>
#include <QUrl>
#include <memory>
#include <utility>

ImageMimeHandler::ImageMimeHandler(ApplicationContext *context)
    : m_context(context)
{
}

QList<std::shared_ptr<Item>> ImageMimeHandler::tryReadData(const QMimeData &mimeData)
{
    QPixmap pixmap;

    if (mimeData.hasImage()) {
        const QVariant data = mimeData.imageData();
        if (data.canConvert<QPixmap>()) {
            pixmap = data.value<QPixmap>();
        }
        if (pixmap.isNull() && data.canConvert<QImage>()) {
            pixmap = QPixmap::fromImage(data.value<QImage>());
        }
    }
    if (pixmap.isNull()) {
        for (const QUrl &url : mimeData.urls()) {
            if (url.isLocalFile() && pixmap.load(url.toLocalFile())) {
                break;
            }
        }
    }
    if (pixmap.isNull()) {
        return {};
    }

    const std::shared_ptr<ImageItem> image = std::make_shared<ImageItem>();
    image->setPixmap(std::move(pixmap));

    const QSizeF boxSize{image->pastedSize() / m_context->renderingContext()->zoomFactor()};

    image->setBox({0, 0, boxSize.width(), boxSize.height()});

    return {image};
}

void ImageMimeHandler::contributeData(QMimeData &mimeData, const QList<std::shared_ptr<Item>> &selectedItems)
{
    if (selectedItems.size() != 1 || selectedItems[0]->formType() != Item::FormType::Image) {
        return;
    }

    const ImageItem *item = static_cast<ImageItem *>(&*selectedItems[0]);

    mimeData.setImageData(item->pixmap().toImage());
}

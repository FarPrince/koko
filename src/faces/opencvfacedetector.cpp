/*
 * SPDX-FileCopyrightText: 2026 FarPrince
 * SPDX-License-Identifier: LGPL-2.0-or-later
 */

#include "opencvfacedetector.h"

#ifdef KOKO_HAVE_OPENCV

#include <QFileInfo>

#include <opencv2/imgproc.hpp>

#include <cmath>

OpenCvFaceDetector::OpenCvFaceDetector(const QString &detectorModel, const QString &recognizerModel)
{
    if (!QFileInfo::exists(detectorModel) || !QFileInfo::exists(recognizerModel)) {
        m_error = QStringLiteral("Face models not found. Expected %1 and %2 (see src/faces/README.md).").arg(detectorModel, recognizerModel);
        return;
    }
    try {
        m_detector = cv::FaceDetectorYN::create(detectorModel.toStdString(), "", cv::Size(320, 320), 0.8f, 0.3f, 5000);
        m_recognizer = cv::FaceRecognizerSF::create(recognizerModel.toStdString(), "");
    } catch (const cv::Exception &e) {
        m_error = QString::fromUtf8(e.what());
        m_detector.release();
        m_recognizer.release();
    }
}

bool OpenCvFaceDetector::isAvailable() const
{
    return !m_detector.empty() && !m_recognizer.empty();
}

QString OpenCvFaceDetector::errorString() const
{
    return m_error;
}

QVector<DetectedFace> OpenCvFaceDetector::detect(const QImage &input)
{
    QVector<DetectedFace> result;
    if (!isAvailable() || input.isNull()) {
        return result;
    }

    try {
        QImage rgb = input.convertToFormat(QImage::Format_RGB888);
        constexpr int maxSide = 1280;
        if (qMax(rgb.width(), rgb.height()) > maxSide) {
            rgb = rgb.scaled(maxSide, maxSide, Qt::KeepAspectRatio, Qt::SmoothTransformation);
        }

        cv::Mat rgbMat(rgb.height(), rgb.width(), CV_8UC3, const_cast<uchar *>(rgb.constBits()), static_cast<size_t>(rgb.bytesPerLine()));
        cv::Mat bgr;
        cv::cvtColor(rgbMat, bgr, cv::COLOR_RGB2BGR);

        m_detector->setInputSize(bgr.size());
        cv::Mat faces;
        m_detector->detect(bgr, faces);

        for (int i = 0; i < faces.rows; ++i) {
            cv::Mat row = faces.row(i);
            DetectedFace face;
            const float x = row.at<float>(0, 0);
            const float y = row.at<float>(0, 1);
            const float w = row.at<float>(0, 2);
            const float h = row.at<float>(0, 3);
            face.score = row.at<float>(0, 14);
            const QRectF box = QRectF(x / bgr.cols, y / bgr.rows, w / bgr.cols, h / bgr.rows).intersected(QRectF(0, 0, 1, 1));
            if (box.isEmpty()) {
                continue;
            }
            face.box = box;

            cv::Mat aligned;
            cv::Mat feature;
            m_recognizer->alignCrop(bgr, row, aligned);
            m_recognizer->feature(aligned, feature);
            feature = feature.clone();

            const float *data = feature.ptr<float>(0);
            const int n = static_cast<int>(feature.total());
            double norm = 0;
            for (int k = 0; k < n; ++k) {
                norm += double(data[k]) * data[k];
            }
            norm = std::sqrt(norm);
            if (norm <= 0) {
                continue;
            }
            face.embedding.reserve(n);
            for (int k = 0; k < n; ++k) {
                face.embedding.append(float(data[k] / norm));
            }
            result.append(face);
        }
    } catch (const cv::Exception &e) {
        m_error = QString::fromUtf8(e.what());
    }
    return result;
}

#endif

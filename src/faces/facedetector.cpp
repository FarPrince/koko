/*
 * SPDX-FileCopyrightText: 2026 FarPrince
 * SPDX-License-Identifier: LGPL-2.0-or-later
 */

#include "facedetector.h"

#include <QDir>
#include <QSettings>
#include <QStandardPaths>

#ifdef KOKO_HAVE_OPENCV
#include "opencvfacedetector.h"
#endif

NullFaceDetector::NullFaceDetector(const QString &reason)
    : m_reason(reason)
{
}

bool NullFaceDetector::isAvailable() const
{
    return false;
}

QString NullFaceDetector::errorString() const
{
    return m_reason;
}

QVector<DetectedFace> NullFaceDetector::detect(const QImage &)
{
    return {};
}

QString FaceDetector::modelDirectory()
{
    const QByteArray env = qgetenv("KOKO_FACE_MODEL_PATH");
    if (!env.isEmpty()) {
        return QString::fromLocal8Bit(env);
    }
    const QString configured = QSettings().value(QStringLiteral("faces/modelPath")).toString();
    if (!configured.isEmpty()) {
        return configured;
    }
    return QStandardPaths::writableLocation(QStandardPaths::GenericDataLocation) + QStringLiteral("/koko/models");
}

QString FaceDetector::detectorModelFile()
{
    return QDir(modelDirectory()).filePath(QStringLiteral("face_detection_yunet_2023mar.onnx"));
}

QString FaceDetector::recognizerModelFile()
{
    return QDir(modelDirectory()).filePath(QStringLiteral("face_recognition_sface_2021dec.onnx"));
}

bool FaceDetector::openCvSupport()
{
#ifdef KOKO_HAVE_OPENCV
    return true;
#else
    return false;
#endif
}

std::unique_ptr<FaceDetector> FaceDetector::create()
{
#ifdef KOKO_HAVE_OPENCV
    return std::make_unique<OpenCvFaceDetector>(detectorModelFile(), recognizerModelFile());
#else
    return std::make_unique<NullFaceDetector>(QStringLiteral("Gallery was built without OpenCV; face recognition is disabled."));
#endif
}

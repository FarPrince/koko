/*
 * SPDX-FileCopyrightText: 2026 FarPrince
 * SPDX-License-Identifier: LGPL-2.0-or-later
 */

#pragma once

#include <QImage>
#include <QRectF>
#include <QString>
#include <QVector>

#include <memory>

/*! A face found in an image. The box is normalised to 0..1 relative to the (EXIF-rotated) image. */
struct DetectedFace {
    QRectF box;
    float score = 0.0f;
    QVector<float> embedding; //!< L2-normalised feature vector (empty if recognition is unavailable)
};

/*! Abstract face detector + recogniser. Instances are NOT thread safe; create one per thread. */
class FaceDetector
{
public:
    virtual ~FaceDetector() = default;

    /*! True when models are loaded and detect() can return results. */
    virtual bool isAvailable() const = 0;
    virtual QString errorString() const = 0;
    virtual QVector<DetectedFace> detect(const QImage &image) = 0;

    /*! Directory holding the ONNX models. Resolved from (in order) the KOKO_FACE_MODEL_PATH
     *  environment variable, the QSettings key "faces/modelPath", or <GenericData>/koko/models. */
    static QString modelDirectory();
    static QString detectorModelFile();
    static QString recognizerModelFile();

    /*! Creates the OpenCV implementation if compiled in, otherwise a NullFaceDetector. */
    static std::unique_ptr<FaceDetector> create();
    static bool openCvSupport();
};

/*! Detector used when OpenCV is not available: finds nothing. */
class NullFaceDetector : public FaceDetector
{
public:
    explicit NullFaceDetector(const QString &reason = QString());
    bool isAvailable() const override;
    QString errorString() const override;
    QVector<DetectedFace> detect(const QImage &) override;

private:
    QString m_reason;
};

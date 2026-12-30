/*
 * SPDX-FileCopyrightText: 2026 FarPrince
 * SPDX-License-Identifier: LGPL-2.0-or-later
 */

#pragma once

#ifdef KOKO_HAVE_OPENCV

#include "facedetector.h"

#include <opencv2/core.hpp>
#include <opencv2/objdetect/face.hpp>

/*! YuNet (detection) + SFace (recognition) via OpenCV's cv::FaceDetectorYN / cv::FaceRecognizerSF. */
class OpenCvFaceDetector : public FaceDetector
{
public:
    OpenCvFaceDetector(const QString &detectorModel, const QString &recognizerModel);

    bool isAvailable() const override;
    QString errorString() const override;
    QVector<DetectedFace> detect(const QImage &image) override;

private:
    cv::Ptr<cv::FaceDetectorYN> m_detector;
    cv::Ptr<cv::FaceRecognizerSF> m_recognizer;
    QString m_error;
};

#endif

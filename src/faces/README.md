# On-device face recognition

Koko can detect, recognise and group faces entirely on the device. Nothing is uploaded.

## Build

Face recognition needs OpenCV (core, imgproc, objdetect, dnn, version 4.5.4 or newer for
`cv::FaceDetectorYN` / `cv::FaceRecognizerSF`). It is optional: without OpenCV the app builds with a
`NullFaceDetector`, the People page shows a hint and no faces are found. CMake defines
`KOKO_HAVE_OPENCV` when OpenCV is found.

## Models (not bundled)

The People page has a **Download face models** button that fetches both files when you ask for it.
To do it by hand, download the two ONNX models from the OpenCV Zoo into `~/.local/share/koko/models/`
(or any directory given by the `KOKO_FACE_MODEL_PATH` environment variable or the
`faces/modelPath` QSettings key):

| Purpose | File | URL | Licence |
| --- | --- | --- | --- |
| Detection (YuNet) | `face_detection_yunet_2023mar.onnx` | https://github.com/opencv/opencv_zoo/raw/main/models/face_detection_yunet/face_detection_yunet_2023mar.onnx | MIT |
| Recognition (SFace) | `face_recognition_sface_2021dec.onnx` | https://github.com/opencv/opencv_zoo/raw/main/models/face_recognition_sface/face_recognition_sface_2021dec.onnx | Apache-2.0 |

```sh
mkdir -p ~/.local/share/koko/models && cd ~/.local/share/koko/models
curl -LO https://github.com/opencv/opencv_zoo/raw/main/models/face_detection_yunet/face_detection_yunet_2023mar.onnx
curl -LO https://github.com/opencv/opencv_zoo/raw/main/models/face_recognition_sface/face_recognition_sface_2021dec.onnx
```

Check the licence file in each OpenCV Zoo model directory before redistributing the models.

## How it works

* `FaceDetector` - interface; `OpenCvFaceDetector` (YuNet + SFace) or `NullFaceDetector`.
* `FaceStorage` - SQLite (`~/.local/share/koko/faces.sqlite3`): `people`, `faces` (bbox, embedding BLOB,
  personId) and `scanned`. Faces join the existing person whose mean embedding has cosine similarity
  >= 0.363 (SFace's recommended threshold), otherwise a new person is created. People can be renamed and merged.
* `FaceIndexer` - single background worker (QThreadPool) scanning images from `ImageStorage`.
* `FaceImageProvider` - `image://faces/person/<id>` and `image://faces/face/<id>` cropped thumbnails.
* QML: `PeopleModel`, `PersonImagesModel`, `FacesForImageModel`, singleton `FaceIndexer`.

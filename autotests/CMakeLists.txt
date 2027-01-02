# SPDX-FileCopyrightText: 2014  Vishesh Handa <vhanda@kde.org>
# SPDX-License-Identifier: LGPL-2.1-or-later

ecm_add_test(fileinfotest.cpp ../src/fileinfo.cpp
    TEST_NAME "fileinfotest"
    LINK_LIBRARIES Qt::Test Qt::Gui Qt::Qml KF6::KIOCore
)

ecm_add_test(kdtreetest.cpp ../src/kdtree.cpp
    TEST_NAME "kdtreetest"
    LINK_LIBRARIES Qt::Test
)

ecm_add_test(reversegeocodertest.cpp ../src/reversegeocoder.cpp ../src/kdtree.cpp
    TEST_NAME "reversegeocodertest"
    LINK_LIBRARIES Qt::Test
)

ecm_add_test(librarypathstest.cpp
    TEST_NAME "librarypathstest"
    LINK_LIBRARIES Qt::Test
)

ecm_add_test(phototimetest.cpp
    TEST_NAME "phototimetest"
    LINK_LIBRARIES Qt::Test
)

ecm_add_test(tilemaptest.cpp
    TEST_NAME "tilemaptest"
    LINK_LIBRARIES Qt::Test koko_static
)

ecm_add_test(picturereadtest.cpp
    TEST_NAME "picturereadtest"
    LINK_LIBRARIES Qt::Test koko_static
)

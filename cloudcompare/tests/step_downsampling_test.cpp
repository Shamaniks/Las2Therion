// CloudCompare side of Step Downsampling: C++ -> Python backend -> new cloud. The
// selection itself is tested by tests/test_step_downsampling.py. Not part of the
// plugin build. Build the plugin in-tree first, then (Linux, from the repository root):
//   CC=<CloudCompare source>; B=<its build folder>; CORE=$CC/libs/qCC_db/extern/CCCoreLib
//   g++ -std=c++17 -fPIC -Icloudcompare/include -I$CC/libs/qCC_db/include -I$CORE/include
//       -I$B/libs/qCC_db -I$B/libs/qCC_db/extern/CCCoreLib/exports
//       cloudcompare/tests/step_downsampling_test.cpp
//       cloudcompare/src/StepDownsamplingJob.cpp cloudcompare/src/PythonBridge.cpp
//       -L$B/libs/qCC_db -L$B/libs/qCC_db/extern/CCCoreLib -lQCC_DB_LIB -lCCCoreLib
//       $(pkg-config --cflags --libs Qt6Widgets Qt6OpenGL)
//       $(python3-config --includes --ldflags --embed) -ldl -o step_downsampling_test
// Add the two -L folders to LD_LIBRARY_PATH and run it with the package folder:
//   ./step_downsampling_test $B/Las2Therion-package/Las2Therion_python
// The interpreter needs NumPy and SciPy. On Linux it may also need
// LD_PRELOAD=libpython3.X.so.1.0 so that they can find the Python symbols.
#include <Python.h> // before Qt, whose "slots" macro breaks it

#include "StepDownsamplingJob.h"

#include <ccPointCloud.h>
#include <ccScalarField.h>

#include <QApplication>
#include <QElapsedTimer>
#include <cstdio>
#include <limits>
#include <memory>
#include <vector>

static int failures = 0;
static void check(bool ok, const char *name)
{
    std::printf("%s  %s\n", ok ? "PASS" : "FAIL", name);
    failures += ok ? 0 : 1;
}

int main(int argc, char **argv)
{
    if (argc < 2)
    {
        std::printf("usage: %s <folder with the Python packages>\n", argv[0]);
        return 2;
    }
    Py_Initialize(); // Python Runtime's job inside CloudCompare; this thread holds the GIL
    QApplication app(argc, argv);
    const std::string packages = argv[1];

    const std::vector<float> x{0, 2, 4, 7, 8, 12, 14};
    auto source = std::make_unique<ccPointCloud>("track %2");
    source->reserve(static_cast<unsigned>(x.size()));
    for (float v : x)
        source->addPoint({v, 0, 0});

    const int sfIndex = source->addScalarField("Gps Time");
    auto time = source->getScalarField(sfIndex);
    time->resizeSafe(source->size());
    for (unsigned i = 0; i < source->size(); ++i)
        time->setValue(i, 3.0e8 + 0.125 * i + 0.0003 * i * i);
    time->computeMinAndMax();
    source->setCurrentDisplayedScalarField(sfIndex);
    source->reserveTheRGBTable();
    for (unsigned i = 0; i < source->size(); ++i)
        source->addColor(ccColor::Rgba(static_cast<ColorCompType>(i), 0, 0, 255));
    source->setGlobalShift({-500000, -4000000, -100});
    source->setEnabled(false);
    source->setVisible(false);

    std::vector<double> before;
    for (unsigned i = 0; i < source->size(); ++i)
        before.push_back(time->getValue(i));

    QString error;
    std::unique_ptr<ccPointCloud> output(createStepDownsampledCloud(*source, 5, packages, nullptr, error));
    if (!output)
    {
        std::printf("FAIL  output created: %s\n", qPrintable(error));
        return 1;
    }
    const std::vector<unsigned> kept{0, 3, 5, 6};
    bool exact = output->size() == 4 && output->getNumberOfScalarFields() == 1
                 && output->getScalarField(0)->getName() == "Gps Time";
    for (unsigned i = 0; exact && i < kept.size(); ++i)
        exact = output->getScalarField(0)->getValue(i) == before[kept[i]]
                && output->getPoint(i)->x == x[kept[i]] && output->getPointColor(i).r == kept[i];
    check(exact, "order, coordinates, colours and GPS Time are copied bit for bit");
    check(output->getGlobalShift().x == -500000 && output->getGlobalShift().z == -100
              && output->getGlobalScale() == source->getGlobalScale(),
          "global shift and scale");
    check(output->getName() == "track %2.step_5m", "name");
    check(output->isEnabled() && output->isVisible() && !output->getParent(), "shown, not attached");

    bool unchanged = source->size() == x.size() && !source->isEnabled() && !source->isVisible();
    for (unsigned i = 0; unchanged && i < source->size(); ++i)
        unchanged = source->getPoint(i)->x == x[i] && time->getValue(i) == before[i];
    check(unchanged, "input is unchanged");

    {
        // Local coordinates are global ones times the scale: step 10 m is 5 local units.
        source->setGlobalScale(0.5);
        std::unique_ptr<ccPointCloud> scaled(
            createStepDownsampledCloud(*source, 10, packages, nullptr, error));
        check(scaled && scaled->size() == 4 && scaled->getPoint(1)->x == 7.0f, "step is in global metres");
        source->setGlobalScale(1.0);
    }

    source.reset();
    check(output->getPoint(3)->x == 14.0f, "output outlives the input");

    {
        ccPointCloud bad("bad");
        bad.reserve(2);
        bad.addPoint({0, 0, 0});
        bad.addPoint({std::numeric_limits<float>::infinity(), 0, 0});
        std::unique_ptr<ccPointCloud> none(createStepDownsampledCloud(bad, 5, packages, nullptr, error));
        check(!none && error.contains("#1 "), "backend error reaches the frontend");
        check(!PyErr_Occurred(), "no Python exception is left pending");
    }
    {
        ccPointCloud big("big");
        big.reserve(2000000);
        for (unsigned i = 0; i < 2000000; ++i)
            big.addPoint({0.01f * i, 0, 0});
        QElapsedTimer timer;
        timer.start();
        std::unique_ptr<ccPointCloud> thinned(createStepDownsampledCloud(big, 5, packages, nullptr, error));
        std::printf("      2,000,000 points: %lld ms, %u kept\n", static_cast<long long>(timer.elapsed()),
                    thinned ? thinned->size() : 0);
        check(thinned != nullptr, "large cloud");
    }

    std::printf("%d failure(s)\n", failures);
    return failures ? 1 : 0;
}

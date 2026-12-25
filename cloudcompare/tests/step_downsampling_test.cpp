// CloudCompare side of Step Downsampling: C++ -> Python backend -> new cloud. The
// selection itself is tested by tests/test_step_downsampling.py. This program starts
// Python itself, so it does not show that the plugin works inside CloudCompare, where
// Python Runtime initializes the interpreter. Not part of the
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
// The interpreter needs NumPy and SciPy.
#include <Python.h> // before Qt, whose "slots" macro breaks it

#include "StepDownsamplingJob.h"

#include <ccPointCloud.h>
#include <ccScalarField.h>

#include <QApplication>
#include <QElapsedTimer>
#include <QTimer>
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
    std::unique_ptr<ccPointCloud> output(createStepDownsampledCloud(*source, 5, true, packages, error));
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
            createStepDownsampledCloud(*source, 10, true, packages, error));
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
        std::unique_ptr<ccPointCloud> none(createStepDownsampledCloud(bad, 5, true, packages, error));
        check(!none && error.contains("#1 "), "backend error reaches the frontend");
        check(!PyErr_Occurred(), "no Python exception is left pending");
    }
    {
        ccPointCloud zigzag("zigzag");
        zigzag.reserve(5);
        for (float v : {0.0f, 3.0f, 0.0f, 3.0f, 6.0f})
            zigzag.addPoint({v, 0, 0});
        std::unique_ptr<ccPointCloud> path(createStepDownsampledCloud(zigzag, 5, true, packages, error));
        std::unique_ptr<ccPointCloud> straight(createStepDownsampledCloud(zigzag, 5, false, packages, error));
        check(path && path->size() == 3 && path->getPoint(1)->x == 0.0f, "cumulative mode reaches Python");
        check(straight && straight->size() == 2 && straight->getPoint(1)->x == 6.0f,
              "direct mode reaches Python");
        check(zigzag.size() == 5 && zigzag.getPoint(1)->x == 3.0f, "input unchanged after both modes");

        // Slow the backend down and see what the GUI thread does meanwhile.
        PyRun_SimpleString("import threading, time, las2therion_cloudcompare.bridge as b\n"
                           "real = b.downsample\n"
                           "def slow(*args):\n"
                           "    time.sleep(0.5)\n"
                           "    b.off_main = threading.current_thread() is not threading.main_thread()\n"
                           "    return real(*args)\n"
                           "b.downsample = slow\n");
        int ticks = 0;
        QTimer ticker;
        QObject::connect(&ticker, &QTimer::timeout, [&ticks] { ++ticks; });
        ticker.start(20);
        std::unique_ptr<ccPointCloud> slow(createStepDownsampledCloud(zigzag, 5, true, packages, error));
        ticker.stop();
        std::printf("      %d timer ticks during a 0.5 s backend call\n", ticks);
        check(slow && ticks >= 10, "GUI event loop runs while Python works");
        check(PyRun_SimpleString("assert b.off_main") == 0, "Python ran in a worker thread");
        check(PyGILState_Check() == 1, "the GUI thread holds the GIL again");
        check(!QApplication::overrideCursor(), "wait cursor restored");

        ccHObject root("root");
        auto *doomed = new ccPointCloud("doomed");
        doomed->reserve(2);
        doomed->addPoint({0, 0, 0});
        doomed->addPoint({9, 0, 0});
        root.addChild(doomed);
        QTimer::singleShot(100, [&] { root.removeChild(doomed); });
        std::unique_ptr<ccPointCloud> none(
            createStepDownsampledCloud(*doomed, 5, true, packages, error, &root));
        check(!none && error.contains("removed"), "a cloud removed meanwhile gives no output");
        PyRun_SimpleString("b.downsample = real\n");
    }
    {
        ccPointCloud empty("empty");
        std::unique_ptr<ccPointCloud> none(createStepDownsampledCloud(empty, 5, true, packages, error));
        check(!none && error == "The cloud has no points.", "empty cloud is refused");
    }
    {
        // Replace the bridge function to return results that break the interface.
        ccPointCloud two("two");
        two.reserve(2);
        two.addPoint({0, 0, 0});
        two.addPoint({1, 0, 0});
        const auto refused = [&](const char *bytes, const char *message) {
            const std::string code = std::string("import las2therion_cloudcompare.bridge as b\n"
                                                 "b.downsample = lambda xyz, step, cumulative: ")
                                     + bytes + "\n";
            if (PyRun_SimpleString(code.c_str()) != 0)
                return false;
            std::unique_ptr<ccPointCloud> none(createStepDownsampledCloud(two, 5, true, packages, error));
            return !none && error.contains(message) && !PyErr_Occurred();
        };
        check(refused("bytes(5)", "malformed"), "byte count not divisible by 4 is refused");
        check(refused("(2).to_bytes(4, 'little')", "invalid point index"), "index past the end is refused");
        check(refused("None", "TypeError"), "a result that is not bytes is refused");
        PyRun_SimpleString("import importlib, las2therion_cloudcompare.bridge as b\nimportlib.reload(b)\n");
    }
    {
        ccPointCloud big("big");
        big.reserve(2000000);
        for (unsigned i = 0; i < 2000000; ++i)
            big.addPoint({0.01f * i, 0, 0});
        QElapsedTimer timer;
        timer.start();
        std::unique_ptr<ccPointCloud> thinned(createStepDownsampledCloud(big, 5, true, packages, error));
        std::printf("      2,000,000 points: %lld ms, %u kept\n", static_cast<long long>(timer.elapsed()),
                    thinned ? thinned->size() : 0);
        check(thinned != nullptr, "large cloud");
    }

    std::printf("%d failure(s)\n", failures);
    return failures ? 1 : 0;
}

// Tests of StepDownsampling against the real CloudCompare libraries. Not part of the
// plugin build. Build the plugin in-tree first, then (Linux, from the repository root):
//   CC=<CloudCompare source>; B=<its build folder>; CORE=$CC/libs/qCC_db/extern/CCCoreLib
//   g++ -std=c++17 -fPIC -Icloudcompare/include -I$CC/libs/qCC_db/include -I$CORE/include
//       -I$B/libs/qCC_db -I$B/libs/qCC_db/extern/CCCoreLib/exports
//       cloudcompare/tests/step_downsampling_test.cpp cloudcompare/src/StepDownsampling.cpp
//       -L$B/libs/qCC_db -L$B/libs/qCC_db/extern/CCCoreLib -lQCC_DB_LIB -lCCCoreLib
//       $(pkg-config --cflags --libs Qt6Widgets Qt6OpenGL) -o step_downsampling_test
// Add the two -L folders to LD_LIBRARY_PATH to run it.
#include "StepDownsampling.h"

#include <ccPointCloud.h>
#include <ccScalarField.h>

#include <CloudSamplingTools.h>
#include <GenericProgressCallback.h>
#include <ReferenceCloud.h>

#include <QApplication>
#include <QElapsedTimer>
#include <cmath>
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

using Points = std::vector<CCVector3>;
using Indices = std::vector<unsigned>;
using StepDownsampling::Status;

static std::unique_ptr<ccPointCloud> makeCloud(const Points &points)
{
    auto cloud = std::make_unique<ccPointCloud>("track");
    cloud->reserve(static_cast<unsigned>(points.size()));
    for (const CCVector3 &P : points)
        cloud->addPoint(P);
    return cloud;
}

static Points line(const std::vector<float> &segments)
{
    Points p{{0, 0, 0}};
    for (float s : segments)
        p.push_back({p.back().x + s, 0, 0});
    return p;
}

static Indices run(const Points &points, double step, double globalScale = 1.0)
{
    auto cloud = makeCloud(points);
    cloud->setGlobalScale(globalScale);
    CCCoreLib::ReferenceCloud kept(cloud.get());
    if (StepDownsampling::select(*cloud, step, kept).status != Status::Ok)
        return {};
    Indices result;
    for (unsigned i = 0; i < kept.size(); ++i)
        result.push_back(kept.getPointGlobalIndex(i));
    return result;
}

struct CancelledProgress : CCCoreLib::GenericProgressCallback
{
    void update(float) override {}
    void setMethodTitle(const char *) override {}
    void setInfo(const char *) override {}
    void start() override {}
    void stop() override {}
    bool isCancelRequested() override { return true; }
};

int main(int argc, char **argv)
{
    QApplication app(argc, argv);

    check(run(line({1, 1, 1, 1, 1, 1, 1}), 3) == Indices({0, 3, 6, 7}), "regular straight line");
    check(run(line({2, 2, 3, 1, 4, 2}), 5) == Indices({0, 3, 5, 6}), "example from the specification");
    // Fixed thresholds 5, 10, 15 would give 0 1 2 3 here.
    check(run(line({7, 4, 1}), 5) == Indices({0, 1, 3}), "excess is discarded (not fixed thresholds)");
    check(run({{0, 0, 0}, {3, 0, 0}, {3, 2, 0}, {3, 2, 4}, {3, 2, 5}}, 5) == Indices({0, 2, 4}),
          "turns in 3D: path length, not straight-line distance");
    check(run({{0, 0, 0}, {4, 0, 0}, {8, 0, 0}, {4, 0, 0}, {0, 0, 0}}, 4) == Indices({0, 1, 2, 3, 4}),
          "doubling back over the same points");
    check(run({{0, 0, 0}, {0, 0, 0}, {0, 0, 0}, {5, 0, 0}, {5, 0, 0}, {5, 0, 0}, {10, 0, 0}}, 5)
              == Indices({0, 3, 6}),
          "repeated coordinates and stops");
    check(run(line({20, 1}), 5) == Indices({0, 1, 2}), "segment longer than the step, no interpolation");
    check(run(line({1, 1}), 5) == Indices({0, 2}), "shorter than the step");
    check(run(line({5, 0}), 5) == Indices({0, 1, 2}), "final point kept even if it repeats a retained one");
    check(run(line({}), 5) == Indices({0}), "single point");
    // Local coordinates are global ones times the scale.
    check(run(line({1, 1, 1, 1, 1, 1}), 5, 0.5) == Indices({0, 3, 6}), "step is in global metres");

    {
        ccPointCloud empty("empty");
        CCCoreLib::ReferenceCloud kept(&empty);
        check(StepDownsampling::select(empty, 5, kept).status == Status::EmptyCloud, "empty cloud");
    }
    for (double bad : {0.0, -1.0, std::nan(""), std::numeric_limits<double>::infinity()})
    {
        auto cloud = makeCloud(line({1}));
        CCCoreLib::ReferenceCloud kept(cloud.get());
        check(StepDownsampling::select(*cloud, bad, kept).status == Status::InvalidStep, "invalid step");
    }
    for (float bad : {std::nanf(""), std::numeric_limits<float>::infinity()})
    {
        for (unsigned at : {0u, 2u})
        {
            Points points = line({1, 1, 1});
            auto cloud = makeCloud(points);
            // addPoint() turns a NaN point into (0, 0, 0), so write into the storage.
            const_cast<CCVector3 *>(cloud->getPointPersistentPtr(at))->y = bad;
            CCCoreLib::ReferenceCloud kept(cloud.get());
            const auto r = StepDownsampling::select(*cloud, 5, kept);
            check(r.status == Status::InvalidPoint && r.invalidIndex == at, "invalid coordinate is reported");
        }
    }
    {
        auto cloud = makeCloud(line({1, 1, 1}));
        CancelledProgress progress;
        QString error;
        check(!StepDownsampling::createCloud(*cloud, 5, error, &progress) && error.isEmpty(), "cancellation");
    }

    // Output cloud: attributes, independence, compatibility.
    auto source = makeCloud(line({2, 2, 3, 1, 4, 2}));
    const int sfIndex = source->addScalarField("Gps Time");
    auto time = source->getScalarField(sfIndex);
    time->resizeSafe(source->size());
    std::vector<double> times;
    for (unsigned i = 0; i < source->size(); ++i)
    {
        times.push_back(3.0e8 + 0.125 * i + 0.0003 * i * i);
        time->setValue(i, times.back());
    }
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
    const Points points = line({2, 2, 3, 1, 4, 2});

    QString error;
    std::unique_ptr<ccPointCloud> output(StepDownsampling::createCloud(*source, 5, error));
    check(output && error.isEmpty() && output->size() == 4, "output created");
    if (!output)
        return 1;

    const Indices kept{0, 3, 5, 6};
    bool exact = output->getNumberOfScalarFields() == 1 && output->getScalarField(0)->getName() == "Gps Time";
    for (unsigned i = 0; exact && i < kept.size(); ++i)
        exact = output->getScalarField(0)->getValue(i) == before[kept[i]]
                && (*output->getPoint(i) - points[kept[i]]).norm2() == 0
                && output->getPointColor(i).r == kept[i];
    check(exact, "order, coordinates, colours and GPS Time are copied bit for bit");
    check(output->getGlobalShift().x == -500000 && output->getGlobalShift().z == -100
              && output->getGlobalScale() == source->getGlobalScale(),
          "global shift and scale");
    check(output->getName() == "track.step_5m", "name");
    check(output->isEnabled() && output->isVisible(), "output is shown even if the input is hidden");
    check(!output->getParent(), "output is not yet attached anywhere");

    bool unchanged = source->size() == points.size() && !source->isEnabled() && !source->isVisible()
                     && source->getName() == "track";
    for (unsigned i = 0; unchanged && i < source->size(); ++i)
        unchanged = (*source->getPoint(i) - points[i]).norm2() == 0 && time->getValue(i) == before[i];
    check(unchanged, "input is unchanged");

    {
        CCCoreLib::CloudSamplingTools::SFModulationParams modulation(false);
        std::unique_ptr<CCCoreLib::ReferenceCloud> spatial(
            CCCoreLib::CloudSamplingTools::resampleCloudSpatially(output.get(), 1.0f, modulation));
        check(spatial && spatial->size() > 0, "output can be subsampled again");
    }
    source.reset(); // the output must not depend on the input
    check(output->getPoint(3)->x == 14.0f, "output outlives the input");
    auto other = makeCloud(line({1}));
    *output += other.get();
    check(output->size() == 6, "output can be merged");

    {
        Points many(2000000);
        for (unsigned i = 0; i < many.size(); ++i)
            many[i] = {0.01f * i, 0, 0};
        auto big = makeCloud(many);
        QElapsedTimer timer;
        timer.start();
        std::unique_ptr<ccPointCloud> thinned(StepDownsampling::createCloud(*big, 5, error));
        std::printf("      2,000,000 points: %lld ms, %u kept\n", static_cast<long long>(timer.elapsed()),
                    thinned ? thinned->size() : 0);
        check(thinned != nullptr, "large cloud");
    }

    std::printf("%d failure(s)\n", failures);
    return failures ? 1 : 0;
}

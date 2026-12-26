import math

import numpy as np
import pytest

import las2therion.step_downsampling as module
from las2therion import Cancelled, Las2TherionError, step_downsample


def line(*segments):
    """Points on the x axis separated by the given segment lengths."""
    x = np.cumsum([0.0, *segments])
    return np.c_[x, 0 * x, 0 * x]


def kept(xyz, step, **kwargs):
    return step_downsample(xyz, step, **kwargs).tolist()


def reference(xyz, step):
    """The algorithm as specified, written point by point."""
    result, travelled = [0], 0.0
    for i in range(1, len(xyz)):
        travelled += math.dist(xyz[i - 1], xyz[i])
        if travelled >= step:
            result.append(i)
            travelled = 0.0
    if result[-1] != len(xyz) - 1:
        result.append(len(xyz) - 1)
    return result


def test_empty_and_single_point():
    assert kept(np.empty((0, 3)), 5) == []
    assert kept([[1, 2, 3]], 5) == [0]


@pytest.mark.parametrize(
    "xyz, step, expected",
    [
        (line(1, 1, 1, 1, 1, 1, 1), 3, [0, 3, 6, 7]),
        (line(2, 2, 3, 1, 4, 2), 5, [0, 3, 5, 6]),
        (line(7, 4, 1), 5, [0, 1, 3]),  # thresholds 5, 10, 15 would give 0 1 2 3
        (line(20, 1), 5, [0, 1, 2]),  # long segment: nothing is interpolated
        (line(1, 1), 5, [0, 2]),  # shorter than the step
        (line(5, 0), 5, [0, 1, 2]),  # the last point is kept even if it repeats one
    ],
)
def test_straight_lines(xyz, step, expected):
    assert kept(xyz, step) == expected


def test_path_length_in_three_dimensions():
    xyz = [[0, 0, 0], [3, 0, 0], [3, 2, 0], [3, 2, 4], [3, 2, 5]]
    assert kept(xyz, 5) == [0, 2, 4]


def test_return_pass_is_followed_in_order():
    xyz = [[0, 0, 0], [4, 0, 0], [8, 0, 0], [4, 0, 0], [0, 0, 0]]
    assert kept(xyz, 4) == [0, 1, 2, 3, 4]


def test_stops_add_nothing():
    xyz = [[0, 0, 0]] * 3 + [[5, 0, 0]] * 3 + [[10, 0, 0]]
    assert kept(xyz, 5) == [0, 3, 6]
    assert kept([[1, 1, 1]] * 100, 5) == [0, 99]


def test_exact_and_near_exact_boundaries():
    xyz = line(2.5, 2.5, 2.5)
    assert kept(xyz, 5) == [0, 2, 3]
    assert kept(xyz, np.nextafter(5.0, 0)) == [0, 2, 3]
    assert kept(xyz, np.nextafter(5.0, 9)) == [0, 3]
    # Ten segments of exactly the double 0.1 add up to just under 1: no tolerance is applied.
    zigzag = [[0.1 * (i % 2), 0, 0] for i in range(13)]
    assert kept(zigzag, 1.0) == [0, 11, 12]


@pytest.mark.parametrize("seed", range(5))
def test_random_walk_matches_reference_and_invariants(seed):
    xyz = np.cumsum(np.random.default_rng(seed).normal(0, 0.7, (2000, 3)), axis=0)
    result = kept(xyz, 5)
    assert result == reference(xyz.tolist(), 5)
    assert result[0] == 0 and result[-1] == len(xyz) - 1
    assert all(a < b for a, b in zip(result, result[1:]))
    lengths = np.linalg.norm(np.diff(xyz, axis=0), axis=1)
    for a, b in zip(result[:-2], result[1:-1]):  # the last gap may be short
        assert lengths[a:b].sum() >= 5 - 1e-9 > lengths[a : b - 1].sum() - 2e-9


@pytest.mark.parametrize("chunk", [1, 2, 3, 7])
def test_chunk_size_does_not_change_the_result(monkeypatch, chunk):
    xyz = np.cumsum(np.random.default_rng(9).normal(0, 1, (50, 3)), axis=0)
    monkeypatch.setattr(module, "_CHUNK", chunk)
    assert kept(xyz, 3) == reference(xyz.tolist(), 3)


def test_longer_than_one_chunk():
    xyz = line(*[0.01] * 200_000)
    assert kept(xyz, 700) == reference(xyz.tolist(), 700)


def test_translation_does_not_matter_for_exact_coordinates():
    xyz = line(2, 2, 3, 1, 4, 2)
    assert kept(xyz + [500_000, 4_000_000, 100], 5) == kept(xyz, 5)


def test_input_is_not_modified_and_attributes_follow_the_indices():
    xyz = line(2, 2, 3, 1, 4, 2).astype(np.float32)
    before = xyz.copy()
    xyz.flags.writeable = False
    indices = step_downsample(xyz, 5)
    assert np.array_equal(xyz, before)
    assert indices.dtype == np.int64
    times = np.arange(7) + 0.25
    assert times[indices].tolist() == [0.25, 3.25, 5.25, 6.25]


@pytest.mark.parametrize("step", [0, -1, float("nan"), float("inf"), float("-inf")])
def test_invalid_step(step):
    with pytest.raises(Las2TherionError, match="step"):
        step_downsample(line(1), step)


@pytest.mark.parametrize("bad", [np.nan, np.inf, -np.inf])
@pytest.mark.parametrize("at", [0, 2, 3])
def test_non_finite_coordinate_is_reported(bad, at):
    xyz = line(1, 1, 1)
    xyz[at, 1] = bad
    with pytest.raises(Las2TherionError, match=f"#{at} "):
        step_downsample(xyz, 5)


def test_non_finite_single_point():
    with pytest.raises(Las2TherionError, match="#0 "):
        step_downsample([[0, np.nan, 0]], 5)


@pytest.mark.parametrize("shape", [(4,), (4, 2), (2, 2, 3)])
def test_wrong_shape(shape):
    with pytest.raises(Las2TherionError, match="shape"):
        step_downsample(np.zeros(shape), 5)


def test_progress_and_cancel(monkeypatch):
    monkeypatch.setattr(module, "_CHUNK", 2)
    seen = []
    step_downsample(line(1, 1, 1, 1, 1), 5, progress=lambda *a: seen.append(a[1:]))
    assert seen == [(0, 6), (2, 6), (4, 6)]
    with pytest.raises(Cancelled):
        step_downsample(line(1, 1, 1), 5, progress=lambda *a: False)


# ---- direct distance from the last kept point


def reference_direct(xyz, step):
    result = [0]
    for i in range(1, len(xyz)):
        if math.dist(xyz[result[-1]], xyz[i]) >= step:
            result.append(i)
    if result[-1] != len(xyz) - 1:
        result.append(len(xyz) - 1)
    return result


def test_cumulative_is_the_default():
    zigzag = [[0, 0, 0], [3, 0, 0], [0, 0, 0], [3, 0, 0], [6, 0, 0]]
    assert kept(zigzag, 5) == kept(zigzag, 5, cumulative=True) == [0, 2, 4]
    assert kept(zigzag, 5, cumulative=False) == [0, 4]


@pytest.mark.parametrize(
    "xyz, step, expected",
    [
        (np.empty((0, 3)), 5, []),
        ([[1, 2, 3]], 5, [0]),
        (line(1, 1, 1, 1, 1, 1, 1), 3, [0, 3, 6, 7]),
        (line(20, 1), 5, [0, 1, 2]),
        (line(1, 1), 5, [0, 2]),
        ([[0, 0, 0], [4, 0, 0], [4, 3, 0], [4, 3, 1]], 5, [0, 2, 3]),  # exactly 5
        ([[0, 0, 0], [8, 0, 0], [4, 0, 0], [0, 0, 0]], 4, [0, 1, 2, 3]),  # return pass
        ([[0, 0, 0]] * 3 + [[5, 0, 0]] * 3, 5, [0, 3, 5]),  # stops
    ],
)
def test_direct_distance(xyz, step, expected):
    assert kept(xyz, step, cumulative=False) == expected


@pytest.mark.parametrize("cumulative", [True, False])
@pytest.mark.parametrize("chunk", [1, 7, 65536])
def test_both_modes_match_their_definition(monkeypatch, cumulative, chunk):
    monkeypatch.setattr(module, "_CHUNK", chunk)
    xyz = np.cumsum(np.random.default_rng(3).normal(0, 0.7, (3000, 3)), axis=0)
    before = xyz.copy()
    result = kept(xyz, 5, cumulative=cumulative)
    assert result == (reference if cumulative else reference_direct)(xyz.tolist(), 5)
    assert result[0] == 0 and result[-1] == len(xyz) - 1
    assert all(a < b for a, b in zip(result, result[1:]))
    assert np.array_equal(xyz, before)


@pytest.mark.parametrize("cumulative", [True, False])
def test_validation_and_cancel_in_both_modes(cumulative):
    with pytest.raises(Las2TherionError, match="step"):
        step_downsample(line(1), 0, cumulative=cumulative)
    with pytest.raises(Las2TherionError, match="#1 "):
        step_downsample([[0, 0, 0], [np.nan, 0, 0]], 5, cumulative=cumulative)
    with pytest.raises(Cancelled):
        step_downsample(line(1, 1), 5, cumulative=cumulative, progress=lambda *a: False)

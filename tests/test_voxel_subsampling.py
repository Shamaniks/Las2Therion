import numpy as np
import pytest

from las2therion import Cancelled, Las2TherionError, voxel_subsample


def cells_of(xyz, size):
    return [tuple(c) for c in np.floor((xyz - xyz.min(axis=0)) / size).astype(int).tolist()]


def test_one_point_per_occupied_voxel():
    xyz = np.array([[0, 0, 0], [0.4, 0.4, 0.4], [1.5, 0, 0], [1.6, 0.1, 0],
                    [0, 1.5, 0], [0, 0, 1.5]])
    kept = voxel_subsample(xyz, 1.0, seed=0)
    assert sorted(cells_of(xyz, 1.0)[i] for i in kept) == sorted(set(cells_of(xyz, 1.0)))
    assert len(kept) == 4


@pytest.mark.parametrize("seed", range(3))
def test_random_cloud(seed):
    xyz = np.random.default_rng(seed).uniform(-20, 20, (5000, 3))
    kept = voxel_subsample(xyz, 3.0, seed=seed)
    cells = cells_of(xyz, 3.0)
    assert kept.dtype == np.int64 and np.all(np.diff(kept) > 0)
    assert 0 <= kept[0] and kept[-1] < len(xyz)  # indices of input points, never new points
    assert len(kept) == len(set(cells)) == len({cells[i] for i in kept})


def test_choice_is_random_and_repeatable_with_a_seed():
    xyz = np.linspace(0, 0.5, 10)[:, None] * [1, 1, 1]
    assert voxel_subsample(xyz, 1, seed=5).tolist() == voxel_subsample(xyz, 1, seed=5).tolist()
    picked = {int(voxel_subsample(xyz, 1, seed=s)[0]) for s in range(200)}
    assert picked == set(range(10))


def test_face_belongs_to_the_upper_voxel():
    assert len(voxel_subsample([[0, 0, 0], [1, 0, 0]], 1.0)) == 2
    assert len(voxel_subsample([[-1.5, 0, 0], [-0.6, 0, 0]], 1.0)) == 1  # grid starts at the minimum


def test_input_is_not_modified_and_attributes_follow_the_indices():
    xyz = np.array([[0, 0, 0], [5, 0, 0], [0, 5, 0]], dtype=np.float32)
    before = xyz.copy()
    xyz.flags.writeable = False
    kept = voxel_subsample(xyz, 1)
    assert np.array_equal(xyz, before)
    assert np.array([10.5, 11.5, 12.5])[kept].tolist() == [10.5, 11.5, 12.5]


def test_empty_and_single_point():
    assert voxel_subsample(np.empty((0, 3)), 1).tolist() == []
    assert voxel_subsample([[1, 2, 3]], 1).tolist() == [0]


@pytest.mark.parametrize("size", [0, -1, float("nan"), float("inf"), float("-inf")])
def test_invalid_voxel_size(size):
    with pytest.raises(Las2TherionError, match="voxel size"):
        voxel_subsample([[0, 0, 0]], size)


def test_voxel_size_too_small_for_the_extent():
    with pytest.raises(Las2TherionError, match="too small"):
        voxel_subsample([[0, 0, 0], [1e6, 0, 0]], 1e-300)


@pytest.mark.parametrize("bad", [np.nan, np.inf])
def test_non_finite_coordinate(bad):
    with pytest.raises(Las2TherionError, match="#1 "):
        voxel_subsample([[0, 0, 0], [bad, 0, 0]], 1)


@pytest.mark.parametrize("shape", [(4,), (4, 2), (2, 2, 3)])
def test_wrong_shape(shape):
    with pytest.raises(Las2TherionError, match="shape"):
        voxel_subsample(np.zeros(shape), 1)


def test_cancel():
    with pytest.raises(Cancelled):
        voxel_subsample([[0, 0, 0]], 1, progress=lambda *a: False)

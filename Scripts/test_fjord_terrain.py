import unittest

import fjord_terrain as terrain


class FjordTerrainTest(unittest.TestCase):
    def test_sea_is_below_the_surface(self):
        for x in (-200, 0, 1500, 3500):
            self.assertLess(terrain.height(x, 0), 0)

    def test_walk_from_cabin_to_pier_is_gentle(self):
        path = [terrain.height(x, 0) for x in range(-420, -301)]
        self.assertTrue(all(0 <= h < 8 for h in path))
        self.assertTrue(all(abs(a - b) < 0.4 for a, b in zip(path, path[1:])))

    def test_mountains_rise_on_both_sides(self):
        for side in (-1, 1):
            self.assertGreater(max(terrain.height(x, side * 2000) for x in range(-500, 2500, 100)), 800)

    def test_mountains_start_near_the_cabin(self):
        for side in (-1, 1):
            self.assertGreater(terrain.height(-395, side * 500), 60)
            self.assertGreater(max(terrain.height(-395, side * y) for y in range(0, 1200, 20)), 500)

    def test_heights_fit_the_landscape(self):
        for x in range(-4000, 4001, 250):
            for y in range(-4000, 4001, 250):
                self.assertLess(abs(terrain.height(x, y)), terrain.MAX_HEIGHT)


if __name__ == '__main__':
    unittest.main()

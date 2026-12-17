"""Camera probe helpers."""
import unittest

import full_engine_coop_installed_camera as camera


class CameraProbeTests(unittest.TestCase):
    def test_screen_right_is_world_x_up_and_y_down(self):
        self.assertTrue(camera.scrolled_right((795, 395), (825, 385)))
        self.assertFalse(camera.scrolled_right((795, 395), (795, 395)))
        self.assertFalse(camera.scrolled_right((795, 395), (825, 395)))
        self.assertFalse(camera.scrolled_right((795, 395), (765, 365)))
        self.assertFalse(camera.scrolled_right((795, 395), None))


if __name__ == "__main__":
    unittest.main()

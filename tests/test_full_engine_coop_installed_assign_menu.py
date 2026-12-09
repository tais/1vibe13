"""Assignment menu probe helpers: stock's shading over the server's checks, the
On Duty line's squad and the yellow lines that bring the kit messages."""
import unittest

import full_engine_coop_installed_assign_menu as menu


class AssignMenuProbeTests(unittest.TestCase):
    def test_main_shading_follows_the_server_checks(self):
        m = menu
        everything_gray = sum(1 << line for line in range(m.MAIN_LINES) if line != m.CANCEL_LINE)
        self.assertEqual(m.main_shading(0), (everything_gray, 0))
        shaded, secondary = m.main_shading(m.DOCTOR_BIT | m.PATIENT_BIT | m.REPAIR_BIT | m.PRACTISE_BIT)
        for line in (m.DOCTOR_LINE, m.PATIENT_LINE, m.REPAIR_LINE, m.TRAIN_LINE, m.CANCEL_LINE):
            self.assertFalse(shaded & (1 << line))
        self.assertEqual(secondary, 0)
        # On Duty and Vehicle stay gray until their boxes come.
        self.assertTrue(shaded & (1 << m.ON_DUTY_LINE) and shaded & (1 << m.VEHICLE_LINE))
        # A missing kit is yellow, and only while the line is not green.
        shaded, secondary = m.main_shading(m.DOCTOR_NO_KIT_BIT | m.REPAIR_NO_KIT_BIT)
        self.assertEqual(secondary, (1 << m.DOCTOR_LINE) | (1 << m.REPAIR_LINE))
        self.assertFalse(shaded & secondary)
        _, secondary = m.main_shading(m.DOCTOR_BIT | m.DOCTOR_NO_KIT_BIT)
        self.assertEqual(secondary, 0)

    def test_submenu_shading(self):
        m = menu
        self.assertEqual(m.training_shading(m.PRACTISE_BIT), (0b01110, 0))
        self.assertEqual(m.training_shading(0), (0b01111, 0))
        self.assertEqual(m.attribute_shading(0b1_1111_1111), (0, 0))
        self.assertEqual(m.attribute_shading(1 << m.STRENGTH), (0b1_1111_0111, 0))
        self.assertEqual(m.repair_shading(m.REPAIR_ITEMS_BIT), (0, 0))
        self.assertEqual(m.repair_shading(0), (1, 0))

    def test_on_duty_names_only_a_squad(self):
        self.assertEqual(menu.on_duty_suffix(0), "(1)")
        self.assertEqual(menu.on_duty_suffix(19), "(20)")
        self.assertIsNone(menu.on_duty_suffix(menu.NATIVE_ON_DUTY))
        self.assertIsNone(menu.on_duty_suffix(menu.NATIVE[menu.TRAIN_SELF]))

    def test_yellow_lines_bring_their_messages(self):
        m = menu
        self.assertEqual(m.yellow_line({"assign_menu": m.DOCTOR_NO_KIT_BIT}), (m.DOCTOR_LINE, m.NO_MED_KIT))
        self.assertEqual(m.yellow_line({"assign_menu": m.REPAIR_NO_KIT_BIT}), (m.REPAIR_LINE, m.NO_REPAIR_KIT))
        self.assertIsNone(m.yellow_line({"assign_menu": m.DOCTOR_BIT | m.DOCTOR_NO_KIT_BIT}))
        self.assertIsNone(m.yellow_line({"assign_menu": 0}))

    def test_line_spot_is_the_line_middle(self):
        box = {"rect": [100, 50, 80, 200], "line_top": 54, "line_height": 12}
        self.assertEqual(menu.line_spot(box, 0), [140, 60])
        self.assertEqual(menu.line_spot(box, 8), [140, 156])


if __name__ == "__main__":
    unittest.main()

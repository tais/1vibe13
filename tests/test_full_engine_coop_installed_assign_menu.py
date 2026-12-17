"""Assignment menu probe helpers: stock's shading over the server's checks, the
On Duty line's squad, the yellow lines that bring the kit messages, the
squad box's squads and shading, and the militia box's shading."""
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
        # On Duty follows CanCharacterOnDuty; Vehicle stays gray.
        self.assertTrue(shaded & (1 << m.ON_DUTY_LINE) and shaded & (1 << m.VEHICLE_LINE))
        shaded, secondary = m.main_shading(m.ON_DUTY_BIT)
        self.assertFalse(shaded & (1 << m.ON_DUTY_LINE) or secondary & (1 << m.ON_DUTY_LINE))
        # Without squads to list (a bad squad size on the server) On Duty is gray.
        shaded, _ = m.main_shading(m.ON_DUTY_BIT, listed=False)
        self.assertTrue(shaded & (1 << m.ON_DUTY_LINE))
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

    def test_squad_box_lists_and_shades_the_servers_squads(self):
        m = menu
        joins = [m.ALREADY_IN, m.JOIN_CAN, m.JOIN_FULL, m.JOIN_CANNOT, m.JOIN_TOO_FAR]
        self.assertEqual(m.squad_joins({"squad_join": joins + [m.NOT_LISTED, m.JOIN_CAN]}), joins)
        self.assertEqual(m.squad_joins({"squad_join": []}), [])
        self.assertEqual(m.squad_joins({}), [])
        # Can green, Cannot gray, the rest yellow; Cancel (the last line) green.
        self.assertEqual(m.squad_shading(joins), (1 << 3, (1 << 0) | (1 << 2) | (1 << 4)))
        self.assertEqual(m.squad_shading([]), (0, 0))
        # Every squad stock refuses brings a box; the merc's own squad and a joinable one none.
        self.assertNotIn(m.ALREADY_IN, m.JOIN_MESSAGE)
        self.assertNotIn(m.JOIN_CAN, m.JOIN_MESSAGE)
        self.assertEqual(m.JOIN_MESSAGE[m.JOIN_MOVING], m.SQUAD_CANNOT)
        self.assertEqual(m.JOIN_MESSAGE[m.JOIN_FULL], m.SQUAD_FULL)

    def test_militia_line_and_box_shading(self):
        m = menu
        # The main box's Militia line is stock's "very basic check", CanCharacterOnDuty.
        shaded, secondary = m.main_shading(m.ON_DUTY_BIT)
        self.assertFalse(shaded & (1 << m.MILITIA_LINE) or secondary & (1 << m.MILITIA_LINE))
        shaded, _ = m.main_shading(m.TRAIN_MILITIA_BIT | m.TRAIN_MILITIA_BASIC_BIT)
        self.assertTrue(shaded & (1 << m.MILITIA_LINE))
        # Train: green when the merc can train now, yellow on the basic check alone, else gray.
        self.assertEqual(m.militia_shading(m.TRAIN_MILITIA_BIT | m.TRAIN_MILITIA_BASIC_BIT), (0, 0))
        self.assertEqual(m.militia_shading(m.TRAIN_MILITIA_BASIC_BIT), (0, 1 << m.MILITIA_TRAIN))
        self.assertEqual(m.militia_shading(m.ON_DUTY_BIT), (1 << m.MILITIA_TRAIN, 0))
        self.assertEqual(m.MILITIA_LINES, ["Train new militia", "Cancel"])

    def test_order_by_menu_takes_only_green_lines(self):
        m = menu
        box = {"shaded": 1 << m.MILITIA_TRAIN, "secondary": 1 << m.ITEMS}
        self.assertFalse(m.green(box, m.MILITIA_TRAIN))  # grey
        self.assertFalse(m.green(box, 0))                # yellow (ITEMS is line 0 too)
        self.assertTrue(m.green({"shaded": 0, "secondary": 0}, m.MILITIA_TRAIN))
        # The model's militia messages follow the squad box's, the fee's question last but one.
        self.assertEqual((m.MILITIA_ENEMIES, m.MILITIA_LEADERSHIP, m.MILITIA_FEE, m.MILITIA_CANT_AFFORD), (9, 12, 16, 17))
        self.assertEqual((m.TRAIN_MILITIA, m.NATIVE[m.TRAIN_MILITIA]), (6, 48))

    def test_line_spot_is_the_line_middle(self):
        box = {"rect": [100, 50, 80, 200], "line_top": 54, "line_height": 12}
        self.assertEqual(menu.line_spot(box, 0), [140, 60])
        self.assertEqual(menu.line_spot(box, 8), [140, 156])


if __name__ == "__main__":
    unittest.main()

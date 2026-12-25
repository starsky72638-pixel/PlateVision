import unittest
from pathlib import Path
from evaluate import annotation, distance, iou


class EvaluationTests(unittest.TestCase):
    def test_green(self):
        p = Path("a-b-1&2_30&40-c-0_0_3_24_25_26_27_28-d-e.jpg")
        self.assertEqual(annotation(p), ("皖AD01234", [1,2,30,40]))

    def test_blue(self):
        p = Path("a-b-1&2_30&40-c-0_0_24_25_26_27_28-d-e.jpg")
        self.assertEqual(annotation(p)[0], "皖A01234")

    def test_invalid(self):
        with self.assertRaises(ValueError):
            annotation(Path("unlabelled.jpg"))

    def test_overlap(self):
        self.assertAlmostEqual(iou([0,0,2,2],[1,1,2,2]),1/7)
        self.assertEqual(iou([1,2,3,4],[0,0,0,0]),0)

    def test_missed_plate(self):
        self.assertEqual(distance("皖AD12345",""),8)

    def test_shift(self):
        self.assertEqual(distance("皖AD12345","皖A12345"),1)


if __name__ == "__main__":
    unittest.main()

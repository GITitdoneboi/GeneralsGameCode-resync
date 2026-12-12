import ctypes
import pathlib
import tempfile
import unittest

import traffic_record as tr


class TrafficRecordTests(unittest.TestCase):
    def setUp(self):
        self.tmp = tempfile.TemporaryDirectory()
        self.path = pathlib.Path(self.tmp.name) / "incident.bin"

    def tearDown(self):
        self.tmp.cleanup()

    def write(self, frames, pre_samples, trailer=b"", incident_frame=180):
        header = tr.Header(b"SALVTRF1", 12, ctypes.sizeof(tr.Sample), incident_frame, 42,
                           pre_samples, 0)
        with self.path.open("wb") as stream:
            stream.write(bytes(header))
            for frame in frames:
                sample = tr.Sample()
                sample.frame = frame
                sample.count = sample.scanned = 1
                sample.objects[0].id = 42
                sample.objects[0].type = b"Ranger"
                sample.objects[0].temporary_state = -1
                if frame == 192:
                    sample.objects_truncated = 1
                stream.write(bytes(sample))
            stream.write(trailer)

    def test_partial_history_and_missing_frames_are_explicit(self):
        self.write([168, 180, 192], 2)
        result = tr.inspect(self.path, 180)
        self.assertFalse(result["prehistory_complete"])
        self.assertFalse(result["posthistory_complete"])
        self.assertEqual(len(result["missing_intervals"]), 2)
        self.assertEqual(result["truncated_samples"], 1)
        self.assertEqual(result["objects_at_requested_frame"][0]["type"], "Ranger")
        self.assertIsNone(result["objects_at_requested_frame"][0]["blocker"])
        self.assertFalse(result["objects_at_requested_frame"][0]["decision_available"])
        self.assertFalse(result["objects_at_requested_frame"][0]["entrance_available"])
        self.assertIsNone(result["objects_at_requested_frame"][0]["temporary_state"])
        self.assertIsNone(result["objects_at_requested_frame"][0]["entrance_x"])
        self.assertFalse(result["checkpoint"]["attempted"])

    def test_rejects_partial_or_wrong_boundary(self):
        self.write([168, 180], 2, b"x")
        with self.assertRaisesRegex(ValueError, "partial sample"):
            tr.inspect(self.path)
        self.write([168, 180], 1)
        with self.assertRaisesRegex(ValueError, "incident frame"):
            tr.inspect(self.path)

    def test_missing_samples_mark_history_incomplete(self):
        frames = [n for n in range(60, 1861, 6) if n not in (600, 1200)]
        self.write(frames, frames.index(960) + 1, incident_frame=960)
        result = tr.inspect(self.path)
        self.assertFalse(result["prehistory_complete"])
        self.assertFalse(result["posthistory_complete"])
        self.assertEqual(len(result["missing_intervals"]), 2)
        self.assertIsNone(result["incident_captured_at"])

    def test_reads_previous_record_layout(self):
        header = tr.Header(b"SALVTRF1", 1, ctypes.sizeof(tr.SampleV1), 180, 42, 1, 0)
        sample = tr.SampleV1()
        sample.frame = 180
        sample.count = sample.scanned = 1
        sample.objects[0].id = 42
        self.path.write_bytes(bytes(header) + bytes(sample))
        record = tr.inspect(self.path, 180)["objects_at_requested_frame"][0]
        self.assertEqual(record["id"], 42)
        self.assertNotIn("blocked_frames", record)

    def test_reads_bounded_ai_blockers(self):
        header = tr.Header(b"SALVTRF1", 12, ctypes.sizeof(tr.Sample), 180, 42, 1, 0)
        sample = tr.Sample()
        sample.frame = 180
        sample.count = sample.scanned = 1
        sample.blocker_drops = 3
        sample.objects[0].id = 42
        sample.objects[0].ai_blocker_count = 2
        sample.objects[0].ai_blockers[0] = 77
        sample.objects[0].ai_blockers[1] = 99
        sample.objects[0].ai_blocker_truncated = 1
        sample.objects[0].flags = 524288 | 2097152
        sample.objects[0].entrance_docker = 99
        sample.objects[0].entrance_source = 1
        sample.objects[0].entrance_x = 12.5
        sample.objects[0].temporary_state = 23
        sample.objects[0].goal_object = 99
        sample.objects[0].path_event_frame = 174
        sample.objects[0].path_event_reasons = 11
        sample.path_event_drops = 2
        self.path.write_bytes(bytes(header) + bytes(sample))
        result = tr.inspect(self.path, 180)
        record = result["objects_at_requested_frame"][0]
        self.assertEqual(record["ai_blockers"], [77, 99])
        self.assertEqual(record["ai_blocker_truncated"], 1)
        self.assertEqual(result["cumulative_blocker_cache_drops"], 3)
        self.assertTrue(record["entrance_available"])
        self.assertEqual(record["entrance_docker"], 99)
        self.assertEqual(record["entrance_x"], 12.5)
        self.assertEqual(record["temporary_state"], 23)
        self.assertEqual(record["goal_object"], 99)
        self.assertTrue(record["path_event_available"])
        self.assertEqual(record["path_event_frame"], 174)
        self.assertEqual(record["path_event_reasons"], 11)
        self.assertEqual(record["path_event_reason_names"],
                         ["invalid_destination", "closest_fallback_attempted", "closest_fallback_failed"])
        self.assertEqual(result["cumulative_path_event_cache_drops"], 2)

    def test_reads_version_five_without_temporary_state(self):
        header = tr.Header(b"SALVTRF1", 5, ctypes.sizeof(tr.SampleV5), 180, 42, 1, 0)
        sample = tr.SampleV5()
        sample.frame = 180
        sample.count = sample.scanned = 1
        sample.objects[0].id = 42
        self.path.write_bytes(bytes(header) + bytes(sample))
        record = tr.inspect(self.path, 180)["objects_at_requested_frame"][0]
        self.assertEqual(record["id"], 42)
        self.assertNotIn("temporary_state", record)

    def test_reads_version_six_without_ground_cells(self):
        header = tr.Header(b"SALVTRF1", 6, ctypes.sizeof(tr.SampleV6), 180, 42, 1, 0)
        sample = tr.SampleV6()
        sample.frame = 180
        sample.count = sample.scanned = 1
        sample.objects[0].id = 42
        self.path.write_bytes(bytes(header) + bytes(sample))
        record = tr.inspect(self.path, 180)["objects_at_requested_frame"][0]
        self.assertNotIn("current_cell_type", record)

    def test_reads_version_seven_without_stall_eligibility(self):
        header = tr.Header(b"SALVTRF1", 7, ctypes.sizeof(tr.SampleV8), 180, 42, 1, 0)
        sample = tr.SampleV8()
        sample.frame = 180
        sample.count = sample.scanned = 1
        self.path.write_bytes(bytes(header) + bytes(sample))
        record = tr.inspect(self.path, 180)["objects_at_requested_frame"][0]
        self.assertIn("current_cell_available", record)
        self.assertNotIn("stall_tracking_eligible", record)

    def test_reads_version_eight_without_command_event(self):
        header = tr.Header(b"SALVTRF1", 8, ctypes.sizeof(tr.SampleV8), 180, 42, 1, 0)
        sample = tr.SampleV8()
        sample.frame = 180
        sample.count = sample.scanned = 1
        self.path.write_bytes(bytes(header) + bytes(sample))
        record = tr.inspect(self.path, 180)["objects_at_requested_frame"][0]
        self.assertIn("stall_tracking_eligible", record)
        self.assertNotIn("command_event_available", record)

    def test_reads_version_nine_without_recent_blocker_event(self):
        header = tr.Header(b"SALVTRF1", 9, ctypes.sizeof(tr.SampleV9), 180, 42, 1, 0)
        sample = tr.SampleV9()
        sample.frame = 180
        sample.count = sample.scanned = 1
        sample.objects[0].flags = 134217728
        sample.objects[0].command_event_frame = 174
        self.path.write_bytes(bytes(header) + bytes(sample))
        record = tr.inspect(self.path, 180)["objects_at_requested_frame"][0]
        self.assertEqual(record["command_event_frame"], 174)
        self.assertNotIn("recent_blockers_available", record)

    def test_reads_version_ten_latest_blocker_event(self):
        header = tr.Header(b"SALVTRF1", 10, ctypes.sizeof(tr.SampleV10), 180, 42, 1, 0)
        sample = tr.SampleV10()
        sample.frame = 180
        sample.count = sample.scanned = 1
        sample.blocker_event_overwrites = 2
        obj = sample.objects[0]
        obj.flags = 268435456
        obj.recent_blocker_frame = 177
        obj.recent_blocker_count = 1
        obj.recent_blockers[0] = 77
        self.path.write_bytes(bytes(header) + bytes(sample))
        result = tr.inspect(self.path, 180)
        record = result["objects_at_requested_frame"][0]
        self.assertEqual((record["recent_blocker_frame"], record["recent_blockers"]), (177, [77]))
        self.assertEqual(result["cumulative_blocker_event_overwrites"], 2)
        self.assertNotIn("recent_blocker_frames", record)

    def test_reads_version_eleven_without_recent_decision(self):
        header = tr.Header(b"SALVTRF1", 11, ctypes.sizeof(tr.SampleV11), 180, 42, 1, 0)
        sample = tr.SampleV11()
        sample.frame = 180
        sample.count = sample.scanned = 1
        sample.objects[0].flags = 268435456
        sample.objects[0].recent_blocker_count = 1
        sample.objects[0].recent_blockers[0] = 77
        sample.objects[0].recent_blocker_frames[0] = 175
        self.path.write_bytes(bytes(header) + bytes(sample))
        record = tr.inspect(self.path, 180)["objects_at_requested_frame"][0]
        self.assertEqual(record["recent_blocker_frames"], [175])
        self.assertNotIn("recent_decision_available", record)

    def test_compact_samples_preserve_empty_and_full_records(self):
        header = tr.Header(b"SALVTRF1", 13, ctypes.sizeof(tr.Sample), 12, 42, 2, 0)
        first, second = tr.Sample(), tr.Sample()
        first.frame = 6
        second.frame = 12
        second.count = 1024
        second.scanned = 1024
        second.objects[0].id = 42
        second.objects[1023].id = 99
        prefix = tr.Sample.objects.offset
        object_size = ctypes.sizeof(tr.Object)
        self.path.write_bytes(bytes(header) + bytes(first)[:prefix] +
                              bytes(second)[:prefix + second.count * object_size])
        result = tr.inspect(self.path, 12)
        self.assertEqual(result["samples"], 2)
        self.assertEqual((result["objects_at_requested_frame"][0]["id"],
                          result["objects_at_requested_frame"][-1]["id"]), (42, 99))
        self.assertLess(self.path.stat().st_size, ctypes.sizeof(header) + 2 * ctypes.sizeof(tr.Sample))

    def test_version_fourteen_reports_path_event_replacements(self):
        header = tr.Header(b"SALVTRF1", 14, ctypes.sizeof(tr.SampleV14), 12, 42, 1, 0)
        sample = tr.SampleV14()
        sample.frame = 12
        sample.count = sample.scanned = 1
        sample.objects[0].flags = 2097152
        sample.objects[0].path_event_frame = 10
        sample.objects[0].path_event_reasons = 32 | 2 | 4
        sample.path_event_overwrites = 3
        size = tr.SampleV14.objects.offset + ctypes.sizeof(tr.Object)
        self.path.write_bytes(bytes(header) + bytes(sample)[:size])
        result = tr.inspect(self.path, 12)
        self.assertEqual(result["cumulative_path_event_overwrites"], 3)
        self.assertEqual(result["objects_at_requested_frame"][0]["path_event_reasons"], 38)
        self.assertEqual(result["objects_at_requested_frame"][0]["path_event_reason_names"],
                         ["closest_fallback_attempted", "closest_fallback_found_path", "primary_result_null"])
        self.assertEqual(result["objects_at_requested_frame"][0]["path_event_unknown_reason_bits"], 0)

        header.version, header.record_size = 13, ctypes.sizeof(tr.Sample)
        old_sample = tr.Sample()
        old_sample.frame = 12
        self.path.write_bytes(bytes(header) + bytes(old_sample)[:tr.Sample.objects.offset])
        self.assertIsNone(tr.inspect(self.path)["cumulative_path_event_overwrites"])

    def test_path_event_future_timestamp_is_invalid(self):
        header = tr.Header(b"SALVTRF1", 14, ctypes.sizeof(tr.SampleV14), 12, 42, 1, 0)
        sample = tr.SampleV14()
        sample.frame, sample.count, sample.scanned = 12, 1, 1
        sample.objects[0].flags = 2097152
        sample.objects[0].path_event_frame = 13
        size = tr.SampleV14.objects.offset + ctypes.sizeof(tr.Object)
        self.path.write_bytes(bytes(header) + bytes(sample)[:size])
        with self.assertRaisesRegex(ValueError, "path event is newer"):
            tr.inspect(self.path, 12)

    def test_compact_samples_reject_partial_data_and_invalid_counts(self):
        header = tr.Header(b"SALVTRF1", 13, ctypes.sizeof(tr.Sample), 12, 42, 1, 0)
        sample = tr.Sample()
        sample.frame = 12
        sample.count = sample.scanned = 1
        prefix = tr.Sample.objects.offset
        raw = bytes(header) + bytes(sample)[:prefix + ctypes.sizeof(tr.Object)]
        for partial in (raw[:ctypes.sizeof(header) + prefix - 1], raw[:-1]):
            self.path.write_bytes(partial)
            with self.assertRaisesRegex(ValueError, "partial sample"):
                tr.inspect(self.path)
        sample.count = 1025
        self.path.write_bytes(bytes(header) + bytes(sample)[:prefix])
        with self.assertRaisesRegex(ValueError, "invalid object or scan count"):
            tr.inspect(self.path)

    def test_explicit_partial_tail_recovery_preserves_only_complete_samples(self):
        prefix = tr.Sample.objects.offset
        object_size = ctypes.sizeof(tr.Object)
        first, second = tr.Sample(), tr.Sample()
        first.frame, first.count, first.scanned, first.objects[0].id = 6, 1, 1, 42
        second.frame, second.count, second.scanned = 12, 1, 1
        complete = bytes(first)[:prefix + object_size]
        header = tr.Header(b"SALVTRF1", 13, ctypes.sizeof(tr.Sample), 6, 42, 1, 0)
        for tail, part in ((bytes(second)[:prefix - 1], "sample_prefix"),
                           (bytes(second)[:prefix + object_size - 1], "objects")):
            self.path.write_bytes(bytes(header) + complete + tail)
            with self.assertRaisesRegex(ValueError, "partial sample"):
                tr.inspect(self.path)
            result = tr.inspect(self.path, 6, allow_partial_tail=True)
            self.assertEqual((result["samples"], result["last_frame"]), (1, 6))
            self.assertEqual(result["partial_tail"]["part"], part)
            self.assertTrue(result["incident_boundary_recorded"])
            self.assertFalse(result["posthistory_complete"])
            self.assertEqual(result["objects_at_requested_frame"][0]["id"], 42)

        header.incident_frame, header.pre_samples = 12, 2
        self.path.write_bytes(bytes(header) + complete + bytes(second)[:prefix - 1])
        result = tr.inspect(self.path, allow_partial_tail=True)
        self.assertFalse(result["incident_boundary_recorded"])
        self.assertFalse(result["prehistory_complete"])
        self.assertEqual(result["samples"], 1)

        self.path.write_bytes(bytes(header))
        result = tr.inspect(self.path, allow_partial_tail=True)
        self.assertEqual(result["samples"], 0)
        self.assertIsNone(result["first_frame"])
        self.assertIsNone(result["captured_samples_eligible_ground_units_complete"])

        header.incident_frame, header.pre_samples = 12, 1
        self.path.write_bytes(bytes(header) + complete)
        with self.assertRaisesRegex(ValueError, "incident frame"):
            tr.inspect(self.path, allow_partial_tail=True)

    def test_partial_tail_recovery_still_rejects_invalid_prefix(self):
        prefix = tr.Sample.objects.offset
        header = tr.Header(b"SALVTRF1", 13, ctypes.sizeof(tr.Sample), 6, 42, 1, 0)
        first, partial = tr.Sample(), tr.Sample()
        first.frame = 6
        partial.frame, partial.count, partial.scanned = 12, 1, 8193
        self.path.write_bytes(bytes(header) + bytes(first)[:prefix] + bytes(partial)[:prefix])
        with self.assertRaisesRegex(ValueError, "invalid object or scan count"):
            tr.inspect(self.path, allow_partial_tail=True)
        partial.scanned, partial.frame = 1, 5
        self.path.write_bytes(bytes(header) + bytes(first)[:prefix] + bytes(partial)[:prefix])
        with self.assertRaisesRegex(ValueError, "out-of-order"):
            tr.inspect(self.path, allow_partial_tail=True)

    def test_partial_tail_recovery_rejects_records_beyond_limit(self):
        prefix = tr.Sample.objects.offset
        header = tr.Header(b"SALVTRF1", 13, ctypes.sizeof(tr.Sample), 6, 42, 1, 0)
        with self.path.open("wb") as stream:
            stream.write(bytes(header))
            for frame in range(6, 1812, 6):
                sample = tr.Sample()
                sample.frame = frame
                stream.write(bytes(sample)[:prefix])
            stream.write(b"x")
        with self.assertRaisesRegex(ValueError, "bounded sample count"):
            tr.inspect(self.path, allow_partial_tail=True)

    def test_recent_decision_timestamp_and_overwrite_loss(self):
        header = tr.Header(b"SALVTRF1", 12, ctypes.sizeof(tr.Sample), 180, 42, 1, 0)
        sample = tr.Sample()
        sample.frame = 180
        sample.count = sample.scanned = 2
        sample.decision_event_overwrites = 4
        obj = sample.objects[0]
        obj.flags = 536870912
        obj.recent_decision_frame = 175
        obj.recent_leader = 77
        obj.recent_decision_blocker = 99
        obj.recent_decision_reason = 4
        obj.recent_requested_speed = 2.0
        obj.recent_limited_speed = 1.0
        self.path.write_bytes(bytes(header) + bytes(sample))
        result = tr.inspect(self.path, 180)
        record, absent = result["objects_at_requested_frame"]
        self.assertEqual((record["recent_decision_frame"], record["recent_leader"],
                          record["recent_decision_blocker"], record["recent_decision_reason"],
                          record["recent_requested_speed"], record["recent_limited_speed"]),
                         (175, 77, 99, 4, 2.0, 1.0))
        self.assertFalse(record["decision_available"])
        self.assertFalse(absent["recent_decision_available"])
        self.assertIsNone(absent["recent_leader"])
        self.assertEqual(result["cumulative_decision_event_overwrites"], 4)
        for bad_frame in (174, 181):
            obj.recent_decision_frame = bad_frame
            self.path.write_bytes(bytes(header) + bytes(sample))
            with self.assertRaisesRegex(ValueError, "recent decision is outside"):
                tr.inspect(self.path, 180)

    def test_recent_blocker_frame_loss_and_availability(self):
        header = tr.Header(b"SALVTRF1", 12, ctypes.sizeof(tr.Sample), 180, 42, 1, 0)
        sample = tr.Sample()
        sample.frame = 180
        sample.count = sample.scanned = 2
        sample.blocker_event_drops = 3
        obj = sample.objects[0]
        obj.flags = 268435456
        obj.recent_blocker_count = 2
        obj.recent_blockers[0], obj.recent_blockers[1] = 77, 99
        obj.recent_blocker_frames[0], obj.recent_blocker_frames[1] = 175, 179
        obj.recent_blocker_truncated = 1
        self.path.write_bytes(bytes(header) + bytes(sample))
        result = tr.inspect(self.path, 180)
        record, absent = result["objects_at_requested_frame"]
        self.assertEqual((record["recent_blocker_frames"], record["recent_blockers"]),
                         ([175, 179], [77, 99]))
        self.assertEqual(record["recent_blocker_truncated"], 1)
        self.assertEqual(result["cumulative_blocker_event_drops"], 3)
        self.assertFalse(absent["recent_blockers_available"])
        self.assertIsNone(absent["recent_blockers"])
        for bad_frame in (174, 181):
            obj.recent_blocker_frames[0] = bad_frame
            self.path.write_bytes(bytes(header) + bytes(sample))
            with self.assertRaisesRegex(ValueError, "outside the sampling interval"):
                tr.inspect(self.path, 180)
        obj.recent_blocker_frames[0] = 180
        obj.recent_blocker_count = 5
        self.path.write_bytes(bytes(header) + bytes(sample))
        with self.assertRaisesRegex(ValueError, "invalid recent AI blocker count"):
            tr.inspect(self.path, 180)

    def test_command_event_availability_loss_and_timestamp(self):
        header = tr.Header(b"SALVTRF1", 12, ctypes.sizeof(tr.Sample), 180, 42, 1, 0)
        sample = tr.Sample()
        sample.frame = 180
        sample.count = sample.scanned = 2
        sample.command_event_drops = 3
        sample.command_event_overwrites = 7
        sample.objects[0].flags = 134217728
        sample.objects[0].command_event_frame = 174
        sample.objects[0].command_event_type = 4
        sample.objects[0].command_event_source = 2
        self.path.write_bytes(bytes(header) + bytes(sample))
        result = tr.inspect(self.path, 180)
        record, absent = result["objects_at_requested_frame"]
        self.assertTrue(record["command_event_available"])
        self.assertEqual((record["command_event_frame"], record["command_event_type"],
                          record["command_event_source"]), (174, 4, 2))
        self.assertEqual(result["cumulative_command_event_cache_drops"], 3)
        self.assertEqual(result["cumulative_command_event_cache_overwrites"], 7)
        self.assertFalse(absent["command_event_available"])
        self.assertIsNone(absent["command_event_type"])
        sample.objects[0].command_event_frame = 181
        self.path.write_bytes(bytes(header) + bytes(sample))
        with self.assertRaisesRegex(ValueError, "newer than its sample"):
            tr.inspect(self.path, 180)

    def test_ground_cell_availability_and_values(self):
        header = tr.Header(b"SALVTRF1", 12, ctypes.sizeof(tr.Sample), 180, 42, 1, 0)
        sample = tr.Sample()
        sample.frame = 180
        sample.count = sample.scanned = 2
        current, missing = sample.objects[:2]
        current.flags = 4194304 | 16777216 | 33554432 | 67108864
        current.current_cell_type = 3
        current.current_cell_obstacle = 77
        current.current_cell_occupant = 42
        current.locomotor_surfaces = 5
        sample.objects[0] = current
        self.path.write_bytes(bytes(header) + bytes(sample))
        record, absent = tr.inspect(self.path, 180)["objects_at_requested_frame"]
        self.assertTrue(record["current_cell_available"])
        self.assertTrue(record["patrol_ordered"])
        self.assertTrue(record["stall_tracking_eligible"])
        self.assertEqual((record["current_cell_type"], record["current_cell_obstacle"],
                          record["current_cell_occupant"], record["locomotor_surfaces"]),
                         (3, 77, 42, 5))
        self.assertFalse(record["goal_ground_cell_available"])
        self.assertIsNone(record["goal_ground_cell_type"])
        self.assertFalse(absent["current_cell_available"])
        self.assertFalse(absent["stall_tracking_eligible"])
        self.assertIsNone(absent["current_cell_obstacle"])
        self.assertIsNone(absent["locomotor_surfaces"])

    def test_reads_version_three_without_entrances(self):
        header = tr.Header(b"SALVTRF1", 3, ctypes.sizeof(tr.SampleV3), 180, 42, 1, 0)
        sample = tr.SampleV3()
        sample.frame = 180
        sample.count = sample.scanned = 1
        sample.objects[0].id = 42
        self.path.write_bytes(bytes(header) + bytes(sample))
        record = tr.inspect(self.path, 180)["objects_at_requested_frame"][0]
        self.assertEqual(record["id"], 42)
        self.assertNotIn("entrance_available", record)

    def test_marks_ground_unit_loss_or_unscanned_tail(self):
        header = tr.Header(b"SALVTRF1", 12, ctypes.sizeof(tr.Sample), 180, 42, 1, 0)
        sample = tr.Sample()
        sample.frame = 180
        sample.scanned = 1100
        sample.count = 1024
        sample.ground_units_seen = 1100
        sample.ground_units_dropped = 76
        for obj in sample.objects:
            obj.flags = 1048576
        self.path.write_bytes(bytes(header) + bytes(sample))
        result = tr.inspect(self.path)
        self.assertFalse(result["captured_samples_eligible_ground_units_complete"])
        self.assertEqual(result["max_ground_units_dropped"], 76)
        sample.scanned = 8192
        sample.ground_units_seen = 1024
        sample.ground_units_dropped = 0
        sample.scan_truncated = 1
        self.path.write_bytes(bytes(header) + bytes(sample))
        self.assertFalse(tr.inspect(self.path)["captured_samples_eligible_ground_units_complete"])


if __name__ == "__main__":
    unittest.main()

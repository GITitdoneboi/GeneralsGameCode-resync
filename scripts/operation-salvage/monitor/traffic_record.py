#!/usr/bin/env python3
"""Inspect experimental local traffic incident recordings without changing them."""

import argparse
import ctypes
import datetime
import json
import pathlib


class Header(ctypes.LittleEndianStructure):
    _pack_ = 4
    _fields_ = [("magic", ctypes.c_char * 8), ("version", ctypes.c_uint32),
                ("record_size", ctypes.c_uint32), ("incident_frame", ctypes.c_uint32),
                ("incident_object", ctypes.c_uint32), ("pre_samples", ctypes.c_uint32),
                ("checkpoint_status", ctypes.c_uint32)]


class ObjectV1(ctypes.LittleEndianStructure):
    _pack_ = 4
    _fields_ = [("id", ctypes.c_uint32)] + [
        (name, ctypes.c_int32) for name in
        ("owner", "ai_state", "path_index", "route", "route_next", "route_direction")
    ] + [(name, ctypes.c_uint32) for name in ("flags", "last_progress", "traffic_wait")] + [
        (name, ctypes.c_float) for name in
        ("x", "y", "z", "heading", "vx", "vy", "goal_x", "goal_y",
         "major_radius", "minor_radius", "height", "bounding_radius")
    ] + [("geometry", ctypes.c_int32)] + [
        (name, ctypes.c_uint32) for name in
        ("decision_frame", "leader", "blocker", "decision_reason")
    ] + [(name, ctypes.c_float) for name in ("requested_speed", "limited_speed")] + [
        ("type", ctypes.c_char * 64)]


class ObjectV2(ctypes.LittleEndianStructure):
    _pack_ = 4
    _fields_ = ObjectV1._fields_ + [
        (name, ctypes.c_int32) for name in
        ("layer", "blocked_frames", "last_command_source", "path_cell_x",
         "path_cell_y", "goal_cell_x", "goal_cell_y")
    ] + [(name, ctypes.c_float) for name in
         ("desired_speed", "max_locomotor_speed", "vz", "path_x", "path_y", "path_z")]


class SampleV1(ctypes.LittleEndianStructure):
    _pack_ = 4
    _fields_ = [(name, ctypes.c_uint32) for name in
                ("frame", "count", "scanned", "scan_truncated", "objects_truncated",
                 "tracking_drops", "incident_object", "queue_drops")] + [
                     ("utc_low", ctypes.c_uint32), ("utc_high", ctypes.c_uint32),
                     ("capture_micros", ctypes.c_uint32),
                     ("objects", ObjectV1 * 1024)]


class SampleV2(ctypes.LittleEndianStructure):
    _pack_ = 4
    _fields_ = SampleV1._fields_[:-1] + [("objects", ObjectV2 * 1024)]


class ObjectV3(ctypes.LittleEndianStructure):
    _pack_ = 4
    _fields_ = ObjectV2._fields_ + [
        ("ai_blocker_count", ctypes.c_uint32), ("ai_blocker_truncated", ctypes.c_uint32),
        ("ai_blockers", ctypes.c_uint32 * 4), ("last_collidee", ctypes.c_uint32),
        ("blocked_speed_limit", ctypes.c_float), ("bump_speed_limit", ctypes.c_float)]


class SampleV3(ctypes.LittleEndianStructure):
    _pack_ = 4
    _fields_ = SampleV1._fields_[:-1] + [
        ("blocker_drops", ctypes.c_uint32), ("decision_drops", ctypes.c_uint32),
        ("objects", ObjectV3 * 1024)]


class ObjectV4(ctypes.LittleEndianStructure):
    _pack_ = 4
    _fields_ = ObjectV3._fields_ + [
        ("entrance_docker", ctypes.c_uint32), ("entrance_source", ctypes.c_uint32),
        ("entrance_x", ctypes.c_float), ("entrance_y", ctypes.c_float),
        ("entrance_z", ctypes.c_float)]


class SampleV4(ctypes.LittleEndianStructure):
    _pack_ = 4
    _fields_ = SampleV3._fields_[:-1] + [
        ("entrance_drops", ctypes.c_uint32), ("entrance_overwrites", ctypes.c_uint32),
        ("objects", ObjectV4 * 1024)]


class SampleV5(ctypes.LittleEndianStructure):
    _pack_ = 4
    _fields_ = SampleV4._fields_[:-1] + [
        ("ground_units_seen", ctypes.c_uint32), ("ground_units_dropped", ctypes.c_uint32),
        ("environment_dropped", ctypes.c_uint32), ("objects", ObjectV4 * 1024)]


class ObjectV6(ctypes.LittleEndianStructure):
    _pack_ = 4
    _fields_ = ObjectV4._fields_ + [
        ("temporary_state", ctypes.c_int32), ("goal_object", ctypes.c_uint32),
        ("path_event_frame", ctypes.c_uint32), ("path_event_reasons", ctypes.c_uint32),
        ("path_event_x", ctypes.c_float), ("path_event_y", ctypes.c_float),
        ("path_event_z", ctypes.c_float)]


class SampleV6(ctypes.LittleEndianStructure):
    _pack_ = 4
    _fields_ = SampleV5._fields_[:-1] + [
        ("path_event_drops", ctypes.c_uint32), ("objects", ObjectV6 * 1024)]


class ObjectV8(ctypes.LittleEndianStructure):
    _pack_ = 4
    _fields_ = ObjectV6._fields_ + [
        ("current_cell_type", ctypes.c_int32), ("goal_ground_cell_type", ctypes.c_int32)
    ] + [(name, ctypes.c_uint32) for name in (
        "current_cell_flags", "current_cell_surfaces", "current_cell_obstacle",
        "current_cell_occupant", "current_cell_goal", "goal_ground_cell_flags",
        "goal_ground_cell_surfaces", "goal_ground_cell_obstacle",
        "goal_ground_cell_occupant", "goal_ground_cell_goal", "locomotor_surfaces")]


class SampleV8(ctypes.LittleEndianStructure):
    _pack_ = 4
    _fields_ = SampleV6._fields_[:-1] + [("objects", ObjectV8 * 1024)]


class ObjectV9(ctypes.LittleEndianStructure):
    _pack_ = 4
    _fields_ = ObjectV8._fields_ + [
        ("command_event_frame", ctypes.c_uint32), ("command_event_type", ctypes.c_int32),
        ("command_event_source", ctypes.c_int32)]


class SampleV9(ctypes.LittleEndianStructure):
    _pack_ = 4
    _fields_ = SampleV8._fields_[:-1] + [
        ("command_event_drops", ctypes.c_uint32), ("command_event_overwrites", ctypes.c_uint32),
        ("objects", ObjectV9 * 1024)]


class ObjectV10(ctypes.LittleEndianStructure):
    _pack_ = 4
    _fields_ = ObjectV9._fields_ + [
        ("recent_blocker_frame", ctypes.c_uint32), ("recent_blocker_count", ctypes.c_uint32),
        ("recent_blocker_truncated", ctypes.c_uint32), ("recent_blockers", ctypes.c_uint32 * 4)]


class SampleV10(ctypes.LittleEndianStructure):
    _pack_ = 4
    _fields_ = SampleV9._fields_[:-1] + [
        ("blocker_event_overwrites", ctypes.c_uint32), ("objects", ObjectV10 * 1024)]


class ObjectV11(ctypes.LittleEndianStructure):
    _pack_ = 4
    _fields_ = ObjectV9._fields_ + [
        ("recent_blocker_count", ctypes.c_uint32), ("recent_blocker_truncated", ctypes.c_uint32),
        ("recent_blockers", ctypes.c_uint32 * 4), ("recent_blocker_frames", ctypes.c_uint32 * 4)]


class SampleV11(ctypes.LittleEndianStructure):
    _pack_ = 4
    _fields_ = SampleV9._fields_[:-1] + [
        ("blocker_event_drops", ctypes.c_uint32), ("objects", ObjectV11 * 1024)]


class Object(ctypes.LittleEndianStructure):
    _pack_ = 4
    _fields_ = ObjectV11._fields_ + [
        (name, ctypes.c_uint32) for name in
        ("recent_decision_frame", "recent_leader", "recent_decision_blocker", "recent_decision_reason")
    ] + [(name, ctypes.c_float) for name in ("recent_requested_speed", "recent_limited_speed")]


class Sample(ctypes.LittleEndianStructure):
    _pack_ = 4
    _fields_ = SampleV11._fields_[:-1] + [
        ("decision_event_overwrites", ctypes.c_uint32), ("objects", Object * 1024)]


class SampleV14(ctypes.LittleEndianStructure):
    _pack_ = 4
    _fields_ = Sample._fields_[:-1] + [
        ("path_event_overwrites", ctypes.c_uint32), ("objects", Object * 1024)]


def inspect(path, requested_frame=None, allow_partial_tail=False):
    path = pathlib.Path(path)
    with path.open("rb") as stream:
        raw = stream.read(ctypes.sizeof(Header))
        if len(raw) != ctypes.sizeof(Header):
            raise ValueError("incomplete incident header")
        header = Header.from_buffer_copy(raw)
        layouts = {1: (SampleV1, ObjectV1), 2: (SampleV2, ObjectV2),
                   3: (SampleV3, ObjectV3), 4: (SampleV4, ObjectV4),
                   5: (SampleV5, ObjectV4), 6: (SampleV6, ObjectV6),
                   7: (SampleV8, ObjectV8), 8: (SampleV8, ObjectV8),
                   9: (SampleV9, ObjectV9), 10: (SampleV10, ObjectV10),
                   11: (SampleV11, ObjectV11), 12: (Sample, Object), 13: (Sample, Object),
                   14: (SampleV14, Object)}
        if (header.magic != b"SALVTRF1" or header.version not in layouts
                or header.record_size != ctypes.sizeof(layouts[header.version][0])
                or not 1 <= header.pre_samples <= 151 or header.checkpoint_status != 0):
            raise ValueError("unsupported or invalid incident header")
        sample_type, object_type = layouts[header.version]
        frames, missing, selected, partial_tail = [], [], None, None
        truncated_samples, tracker_drops, max_queue_drops, max_capture_micros = 0, 0, 0, 0
        max_blocker_drops = None if header.version < 3 else 0
        max_decision_drops = None if header.version < 3 else 0
        max_entrance_drops = None if header.version < 4 else 0
        max_entrance_overwrites = None if header.version < 4 else 0
        max_ground_units_seen = None if header.version < 5 else 0
        max_ground_units_dropped = None if header.version < 5 else 0
        max_environment_dropped = None if header.version < 5 else 0
        max_path_event_drops = None if header.version < 6 else 0
        max_command_event_drops = None if header.version < 9 else 0
        max_command_event_overwrites = None if header.version < 9 else 0
        max_blocker_event_overwrites = None if header.version != 10 else 0
        max_blocker_event_drops = None if header.version < 11 else 0
        max_decision_event_overwrites = None if header.version < 12 else 0
        max_path_event_overwrites = None if header.version < 14 else 0
        ground_coverage = None if header.version < 5 else True
        capture_times = {}
        while True:
            prefix_size = sample_type.objects.offset if header.version >= 13 else header.record_size
            raw = stream.read(prefix_size)
            if not raw:
                break
            if len(frames) >= 301:
                raise ValueError("incident exceeds its bounded sample count")
            if len(raw) != prefix_size:
                if allow_partial_tail:
                    partial_tail = {"part": "sample_prefix" if header.version >= 13 else "sample",
                                    "bytes_read": len(raw),
                                    "bytes_expected": prefix_size}
                    break
                raise ValueError("incident ends with a partial sample")
            if header.version >= 13:
                count_offset = sample_type.count.offset
                count = int.from_bytes(raw[count_offset:count_offset + 4], "little")
                if count > 1024:
                    raise ValueError("invalid object or scan count")
                prefix = sample_type.from_buffer_copy(raw.ljust(header.record_size, b"\0"))
                if prefix.scanned > 8192 or count > prefix.scanned:
                    raise ValueError("invalid object or scan count")
                if (prefix.ground_units_seen > prefix.scanned
                        or prefix.ground_units_dropped > prefix.ground_units_seen
                        or prefix.ground_units_seen - prefix.ground_units_dropped > count
                        or prefix.environment_dropped > prefix.scanned):
                    raise ValueError("invalid ground unit coverage counts")
                if frames and (prefix.frame <= frames[-1] or (prefix.frame - frames[-1]) % 6):
                    raise ValueError("invalid or out-of-order frame")
                length = count * ctypes.sizeof(object_type)
                objects = stream.read(length)
                if len(objects) != length:
                    if allow_partial_tail:
                        partial_tail = {"part": "objects", "bytes_read": len(objects),
                                        "bytes_expected": length}
                        break
                    raise ValueError("incident ends with a partial sample")
                raw = (raw + objects).ljust(header.record_size, b"\0")
            sample = sample_type.from_buffer_copy(raw)
            if sample.count > 1024 or sample.scanned > 8192 or sample.count > sample.scanned:
                raise ValueError("invalid object or scan count")
            if header.version >= 5 and (
                    sample.ground_units_seen > sample.scanned
                    or sample.ground_units_dropped > sample.ground_units_seen
                    or sample.ground_units_seen - sample.ground_units_dropped > sample.count
                    or sample.environment_dropped > sample.scanned):
                raise ValueError("invalid ground unit coverage counts")
            if header.version >= 5 and sum(bool(obj.flags & 1048576)
                    for obj in sample.objects[:sample.count]) != (
                        sample.ground_units_seen - sample.ground_units_dropped):
                raise ValueError("ground unit coverage does not match object records")
            if frames:
                delta = sample.frame - frames[-1]
                if delta <= 0 or delta % 6:
                    raise ValueError("invalid or out-of-order frame")
                if delta > 6:
                    missing.append({"after": frames[-1], "before": sample.frame,
                                    "samples": delta // 6 - 1})
            frames.append(sample.frame)
            truncated_samples += bool(sample.scan_truncated or sample.objects_truncated)
            tracker_drops += sample.tracking_drops
            max_queue_drops = max(max_queue_drops, sample.queue_drops)
            max_capture_micros = max(max_capture_micros, sample.capture_micros)
            if max_blocker_drops is not None:
                max_blocker_drops = max(max_blocker_drops, sample.blocker_drops)
                max_decision_drops = max(max_decision_drops, sample.decision_drops)
            if max_entrance_drops is not None:
                max_entrance_drops = max(max_entrance_drops, sample.entrance_drops)
                max_entrance_overwrites = max(max_entrance_overwrites, sample.entrance_overwrites)
            if max_ground_units_seen is not None:
                max_ground_units_seen = max(max_ground_units_seen, sample.ground_units_seen)
                max_ground_units_dropped = max(max_ground_units_dropped, sample.ground_units_dropped)
                max_environment_dropped = max(max_environment_dropped, sample.environment_dropped)
                ground_coverage = ground_coverage and not sample.ground_units_dropped and not sample.scan_truncated
            if max_path_event_drops is not None:
                max_path_event_drops = max(max_path_event_drops, sample.path_event_drops)
            if max_command_event_drops is not None:
                max_command_event_drops = max(max_command_event_drops, sample.command_event_drops)
                max_command_event_overwrites = max(max_command_event_overwrites, sample.command_event_overwrites)
            if max_blocker_event_overwrites is not None:
                max_blocker_event_overwrites = max(max_blocker_event_overwrites, sample.blocker_event_overwrites)
            if max_blocker_event_drops is not None:
                max_blocker_event_drops = max(max_blocker_event_drops, sample.blocker_event_drops)
            if max_decision_event_overwrites is not None:
                max_decision_event_overwrites = max(max_decision_event_overwrites, sample.decision_event_overwrites)
            if max_path_event_overwrites is not None:
                max_path_event_overwrites = max(max_path_event_overwrites, sample.path_event_overwrites)
            if sample.frame == header.incident_frame:
                ticks = (sample.utc_high << 32) | sample.utc_low
                capture_times["incident_captured_at"] = (
                    (datetime.datetime(1601, 1, 1, tzinfo=datetime.timezone.utc)
                     + datetime.timedelta(microseconds=ticks // 10)).isoformat()
                    if ticks else None)
            if sample.frame == requested_frame:
                selected = []
                for obj in sample.objects[:sample.count]:
                    item = {name: getattr(obj, name) for name, _ in object_type._fields_
                            if name != "type"}
                    if "ai_blockers" in item:
                        if item["ai_blocker_count"] > 4:
                            raise ValueError("invalid AI blocker count")
                        item["ai_blockers"] = list(item["ai_blockers"][:item["ai_blocker_count"]])
                    item["type"] = obj.type.decode("utf-8", errors="replace")
                    item["decision_available"] = bool(obj.flags & 2048)
                    if not item["decision_available"]:
                        for name in ("decision_frame", "leader", "blocker",
                                     "decision_reason", "requested_speed", "limited_speed"):
                            item[name] = None
                    if "entrance_source" in item:
                        item["entrance_available"] = bool(obj.flags & 524288)
                        if not item["entrance_available"]:
                            for name in ("entrance_docker", "entrance_source", "entrance_x",
                                         "entrance_y", "entrance_z"):
                                item[name] = None
                    if "path_event_frame" in item:
                        item["path_event_available"] = bool(obj.flags & 2097152)
                        if item["path_event_available"]:
                            if item["path_event_frame"] > sample.frame:
                                raise ValueError("path event is newer than its sample")
                            reasons = [
                                (1, "invalid_destination"), (2, "closest_fallback_attempted"),
                                (4, "closest_fallback_found_path"), (8, "closest_fallback_failed")]
                            if header.version >= 14:
                                reasons += [(16, "patch_attempted"), (32, "primary_result_null"),
                                            (64, "no_new_path_after_fallback"),
                                            (128, "old_path_present_before_update")]
                            value = item["path_event_reasons"]
                            item["path_event_reason_names"] = [name for bit, name in reasons if value & bit]
                            item["path_event_unknown_reason_bits"] = value & ~sum(bit for bit, _ in reasons)
                        else:
                            for name in ("path_event_frame", "path_event_reasons", "path_event_x",
                                         "path_event_y", "path_event_z"):
                                item[name] = None
                            item["path_event_reason_names"] = None
                            item["path_event_unknown_reason_bits"] = None
                        if item["temporary_state"] in (-1, 999999):
                            item["temporary_state"] = None
                    if "current_cell_type" in item:
                        if header.version >= 8:
                            item["patrol_ordered"] = bool(obj.flags & 33554432)
                            item["stall_tracking_eligible"] = bool(obj.flags & 67108864)
                        for prefix, bit in (("current_cell", 4194304),
                                            ("goal_ground_cell", 8388608)):
                            available = bool(obj.flags & bit)
                            item[prefix + "_available"] = available
                            if not available:
                                for suffix in ("type", "flags", "surfaces", "obstacle",
                                               "occupant", "goal"):
                                    item[prefix + "_" + suffix] = None
                        if not obj.flags & 16777216:
                            item["locomotor_surfaces"] = None
                    if "command_event_frame" in item:
                        item["command_event_available"] = bool(obj.flags & 134217728)
                        if item["command_event_available"]:
                            if item["command_event_frame"] > sample.frame:
                                raise ValueError("command event is newer than its sample")
                        else:
                            for name in ("command_event_frame", "command_event_type", "command_event_source"):
                                item[name] = None
                    if "recent_blocker_count" in item:
                        item["recent_blockers_available"] = bool(obj.flags & 268435456)
                        if item["recent_blockers_available"]:
                            if item["recent_blocker_count"] > 4:
                                raise ValueError("invalid recent AI blocker count")
                            item["recent_blockers"] = list(item["recent_blockers"][:item["recent_blocker_count"]])
                            if header.version == 10:
                                frames_to_check = [item["recent_blocker_frame"]]
                            else:
                                item["recent_blocker_frames"] = list(item["recent_blocker_frames"][:item["recent_blocker_count"]])
                                frames_to_check = item["recent_blocker_frames"]
                            if any(frame > sample.frame or sample.frame - frame >= 6 for frame in frames_to_check):
                                raise ValueError("recent blocker event is outside the sampling interval")
                        else:
                            for name in ("recent_blocker_count", "recent_blocker_truncated",
                                         "recent_blockers", "recent_blocker_frames", "recent_blocker_frame"):
                                if name in item:
                                    item[name] = None
                    if "recent_decision_frame" in item:
                        item["recent_decision_available"] = bool(obj.flags & 536870912)
                        if item["recent_decision_available"]:
                            event_frame = item["recent_decision_frame"]
                            if event_frame > sample.frame or sample.frame - event_frame >= 6:
                                raise ValueError("recent decision is outside the sampling interval")
                        else:
                            for name in ("recent_decision_frame", "recent_leader", "recent_decision_blocker",
                                         "recent_decision_reason", "recent_requested_speed", "recent_limited_speed"):
                                item[name] = None
                    selected.append(item)
        boundary_recorded = len(frames) >= header.pre_samples
        if (boundary_recorded and frames[header.pre_samples - 1] != header.incident_frame) or (
                not boundary_recorded and not allow_partial_tail):
            raise ValueError("incident frame does not match the prehistory")
        return {
            "incident_frame": header.incident_frame, "incident_object": header.incident_object,
            "checkpoint": {"attempted": False, "reason": "not configured"},
            "samples": len(frames), "first_frame": frames[0] if frames else None,
            "last_frame": frames[-1] if frames else None,
            "incident_boundary_recorded": boundary_recorded, "partial_tail": partial_tail,
            "prehistory_complete": boundary_recorded and frames[0] <= header.incident_frame - 900
                and not any(gap["before"] <= header.incident_frame for gap in missing),
            "posthistory_complete": boundary_recorded and not partial_tail and frames[-1] >= header.incident_frame + 900
                and not any(gap["after"] >= header.incident_frame for gap in missing),
            "missing_intervals": missing, "truncated_samples": truncated_samples,
            "tracking_drops": tracker_drops, "cumulative_queue_drops": max_queue_drops,
            "cumulative_blocker_cache_drops": max_blocker_drops,
            "cumulative_decision_cache_drops": max_decision_drops,
            "cumulative_entrance_cache_drops": max_entrance_drops,
            "cumulative_entrance_overwrites": max_entrance_overwrites,
            "captured_samples_eligible_ground_units_complete": ground_coverage if frames else None,
            "max_ground_units_seen": max_ground_units_seen,
            "max_ground_units_dropped": max_ground_units_dropped,
            "max_environment_dropped": max_environment_dropped,
            "cumulative_path_event_cache_drops": max_path_event_drops,
            "cumulative_path_event_overwrites": max_path_event_overwrites,
            "cumulative_command_event_cache_drops": max_command_event_drops,
            "cumulative_command_event_cache_overwrites": max_command_event_overwrites,
            "cumulative_blocker_event_overwrites": max_blocker_event_overwrites,
            "cumulative_blocker_event_drops": max_blocker_event_drops,
            "cumulative_decision_event_overwrites": max_decision_event_overwrites,
            "max_sample_capture_us": max_capture_micros, **capture_times,
            "objects_at_requested_frame": selected,
            "limitations": [
                "prototype: decisions cover only instrumented patrol steering in the sampled frame",
                "a corridor blocker is a predicted steering obstruction, not proof of contact",
                "most terrain/pathfinding rejection details and unrequested entrances are unavailable",
                "object and scan limits can exclude ground units; checkpoint capture is not configured",
            ],
        }


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("path", type=pathlib.Path)
    parser.add_argument("--frame", type=int)
    parser.add_argument("--recover-partial-tail", action="store_true",
                        help="report intact records even when the file ends mid-record")
    args = parser.parse_args()
    try:
        print(json.dumps(inspect(args.path, args.frame, args.recover_partial_tail), indent=2, allow_nan=False))
    except (OSError, ValueError) as exc:
        parser.exit(1, "traffic recording error: %s\n" % exc)


if __name__ == "__main__":
    main()

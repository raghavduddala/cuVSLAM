/*
 * Copyright (c) 2026, NVIDIA CORPORATION. All rights reserved.
 *
 * NVIDIA software released under the NVIDIA Community License is intended to be used to enable
 * the further development of AI and robotics technologies. Such software has been designed, tested,
 * and optimized for use with NVIDIA hardware, and this License grants permission to use the software
 * solely with such hardware.
 * Subject to the terms of this License, NVIDIA confirms that you are free to commercially use,
 * modify, and distribute the software with NVIDIA hardware. NVIDIA does not claim ownership of any
 * outputs generated using the software or derivative works thereof. Any code contributions that you
 * share with NVIDIA are licensed to NVIDIA as feedback under this License and may be incorporated
 * in future releases without notice or attribution.
 * By using, reproducing, modifying, distributing, performing, or displaying any portion or element
 * of the software or derivative works thereof, you agree to be bound by this License.
 */

#ifndef TRAJECTORY_WRITER_H
#define TRAJECTORY_WRITER_H

#include <array>
#include <cstdint>
#include <fstream>
#include <string>
#include <vector>

// Writes estimated trajectories in TUM format for evaluation with evo.
// TUM format: timestamp_s tx ty tz qx qy qz qw (space-separated, no header)
// Quaternion order matches cuVSLAM convention (qx, qy, qz, qw).
// Timestamp is converted from nanoseconds to seconds.
class TrajectoryWriter {
public:
  TrajectoryWriter(const std::string &output_path);
  ~TrajectoryWriter();

  // Add a pose entry. translation = {tx, ty, tz}, rotation = {qx, qy, qz, qw} (cuVSLAM convention)
  void addPose(int64_t timestamp_ns, const std::array<float, 3> &translation, const std::array<float, 4> &rotation);

  // Number of poses written
  size_t size() const { return count_; }

private:
  std::ofstream file_;
  size_t count_ = 0;
};

#endif  // TRAJECTORY_WRITER_H

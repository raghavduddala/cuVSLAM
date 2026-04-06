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

#include "trajectory_writer.h"

#include <iomanip>
#include <iostream>
#include <stdexcept>

TrajectoryWriter::TrajectoryWriter(const std::string &output_path) : file_(output_path) {
  if (!file_.is_open()) {
    throw std::runtime_error("Failed to open trajectory output file: " + output_path);
  }
  // TUM format: no header
}

TrajectoryWriter::~TrajectoryWriter() {
  if (file_.is_open()) {
    file_.close();
    std::cout << "Trajectory saved: " << count_ << " poses written" << std::endl;
  }
}

void TrajectoryWriter::addPose(int64_t timestamp_ns, const std::array<float, 3> &translation,
                               const std::array<float, 4> &rotation) {
  // TUM format: timestamp_s tx ty tz qx qy qz qw (space-separated)
  // cuVSLAM rotation is already {qx, qy, qz, qw} — matches TUM order
  double timestamp_s = static_cast<double>(timestamp_ns) / 1e9;

  file_ << std::fixed << std::setprecision(9) << timestamp_s << " " << std::setprecision(6) << translation[0] << " "
        << translation[1] << " " << translation[2] << " " << rotation[0] << " " << rotation[1] << " " << rotation[2]
        << " " << rotation[3] << std::endl;

  count_++;
}

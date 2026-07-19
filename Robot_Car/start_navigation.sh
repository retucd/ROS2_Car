#!/bin/bash

source /opt/ros/humble/setup.bash
source ~/Robot_Car/install/setup.bash

MAP_FILE=~/Robot_Car/maps/my_map.yaml

gnome-terminal --title="ydlidar" -- bash -c "
source /opt/ros/humble/setup.bash
source ~/Robot_Car/install/setup.bash
ros2 launch ydlidar_ros2_driver ydlidar_launch.py
exec bash
"

sleep 3

gnome-terminal --title="robot_model" -- bash -c "
source /opt/ros/humble/setup.bash
source ~/Robot_Car/install/setup.bash
ros2 launch car_model_urdf display_xacro.launch.py
exec bash
"

sleep 2

gnome-terminal --title="nav2" -- bash -c "
source /opt/ros/humble/setup.bash
source ~/Robot_Car/install/setup.bash
ros2 launch nav2_bringup bringup_launch.py use_sim_time:=false map:=$MAP_FILE
exec bash
"

sleep 2

gnome-terminal --title="rviz_navigation" -- bash -c "
source /opt/ros/humble/setup.bash
source ~/Robot_Car/install/setup.bash
rviz2
exec bash
"

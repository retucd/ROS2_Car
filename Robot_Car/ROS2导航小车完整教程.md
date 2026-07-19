# ROS 2 Humble 导航小车完整教程

## 1. 项目目标

本项目在已有 `car_model_urdf` 机器人模型功能包基础上，实现以下功能：

- 树莓派通过串口与 STM32 下位机通信。
- 键盘控制真实小车运动，并使用思岚 C1 激光雷达完成建图。
- 保存地图后，使用 Nav2 完成自主导航。
- 在终端输入地图坐标 `x y` 并按 Enter，使小车前往指定位置。
- 虚拟机中的 RViz 同时显示地图、雷达、规划路径以及真实小车的实时位置和车轮转动。
- 雷达驱动与导航系统解耦；以后更换雷达时，只要新驱动继续发布 `/scan` 即可。
- 雷达通过独立的 `car_lidar_driver` 功能包和独立 launch 启动，建图与导航不会自动启动任何厂家雷达驱动。
- 提供尺寸一致的完整 URDF 与 Xacro 两个机器人模型版本，供用户按需选择。

## 2. 部署方式

### 树莓派

树莓派运行实时性和硬件相关节点：

- STM32 串口底盘驱动
- 雷达驱动
- `robot_state_publisher`
- `robot_localization` EKF
- `slam_toolbox` 或 Nav2
- 里程计、IMU、TF 和轮关节状态发布

### 虚拟机

虚拟机运行人机交互节点：

- RViz2
- `teleop_twist_keyboard`
- 终端坐标目标发送节点

两端使用相同的 `ROS_DOMAIN_ID`、相同的 DDS 实现，并保证局域网能够传输 ROS 2 DDS 数据。

## 3. 功能包划分

```text
car_model_urdf
├── 现有功能包
├── 保存完整 URDF、Xacro 和 RViz 配置
└── 发布 base_footprint 到各车体部件的 TF

car_base_driver
├── 订阅 /cmd_vel
├── 将线速度和角速度换算成左右轮目标速度
├── 按串口协议向 STM32 发送速度和方向
├── 解析 IMU 与左右轮速度、累计里程
└── 发布 /wheel/odom、/imu/data 和 /joint_states

car_navigation
├── 使用 robot_localization 融合轮速里程计与 IMU
├── 发布 /odom 和 odom -> base_footprint
├── SLAM Toolbox 参数
├── Nav2 参数
├── 建图启动文件
├── 导航启动文件
└── 只启动模型、底盘和导航相关节点，不包含雷达厂家驱动

car_lidar_driver
├── 独立启动思岚 C1
├── 将厂家话题和 frame 统一为 /scan 与 laser_frame
├── 可增加其他厂家雷达 launch
└── 可增加自定义串口解析或 LaserScan 适配节点

car_control_tools
└── 读取终端输入的 x y 坐标并调用 NavigateToPose

sllidar_ros2
└── 思岚 C1 官方底层驱动，仅由 car_lidar_driver 调用
```

### 教程代码编排规则

后续完整教程按功能包分章，每个功能包的全部内容必须放在该功能包对应章节内，不将不同功能包的代码混合排列。每章使用以下固定顺序：

1. 功能与依赖说明。
2. `ros2 pkg create` 创建命令。
3. 完整文件结构。
4. 该功能包全部文件的完整可复制代码。
5. 单独编译命令。
6. 单独运行与验证命令。

`car_model_urdf` 章节同时提供完整 URDF 和完整 Xacro，并明确两者二选一时对应的 launch 写法。`car_base_driver`、`car_lidar_driver`、`car_navigation` 和 `car_control_tools` 的代码分别只出现在自己的章节中。所有功能包讲解完成后，再提供整车联合编译、建图、保存地图、导航和故障排查章节。

### 雷达包与导航包的固定边界

`car_lidar_driver` 必须独立启动，向外提供以下统一接口：

```text
Topic: /scan
Type: sensor_msgs/msg/LaserScan
Frame: laser_frame
```

`car_navigation` 只使用该标准接口，不依赖 `sllidar_ros2` 或任何其他厂家驱动。替换雷达时，只修改 `car_lidar_driver` 内对应的 launch、参数或解析节点，不修改 SLAM Toolbox、Nav2 和底盘代码。

## 4. 串口协议

### 上位机发给下位机

```text
左轮目标速度,右轮目标速度,左轮方向,右轮方向,
```

- 方向 `1` 表示正转。
- 方向 `0` 表示反转。
- ROS 中的负速度转换为绝对速度值加方向位。
- 示例：`0.200,0.150,1,0,`。

### 下位机发给上位机

```text
IMU:ax,ay,az,gx,gy,gz,roll,pitch,yaw;Car_data:left_speed,right_speed,left_distance,right_distance
```

`Car_data` 四个字段依次为：

1. 左轮速度，单位 m/s。
2. 右轮速度，单位 m/s。
3. 左轮累计里程，单位 m。
4. 右轮累计里程，单位 m。

## 5. ROS 接口

| 名称 | 类型 | 发布者 | 使用者 |
|---|---|---|---|
| `/cmd_vel` | `geometry_msgs/msg/Twist` | 键盘或 Nav2 | `car_base_driver` |
| `/scan` | `sensor_msgs/msg/LaserScan` | 雷达驱动 | SLAM/Nav2 |
| `/wheel/odom` | `nav_msgs/msg/Odometry` | `car_base_driver` | `robot_localization` |
| `/imu/data` | `sensor_msgs/msg/Imu` | `car_base_driver` | `robot_localization`/RViz |
| `/odom` | `nav_msgs/msg/Odometry` | `robot_localization` | SLAM/Nav2/RViz |
| `/joint_states` | `sensor_msgs/msg/JointState` | `car_base_driver` | `robot_state_publisher` |
| `/map` | `nav_msgs/msg/OccupancyGrid` | SLAM 或 map_server | Nav2/RViz |
| `navigate_to_pose` | Nav2 Action | 目标输入节点 | Nav2 |

## 6. TF 设计与 RViz 实时运动

建图状态下的 TF 链：

```text
map                         slam_toolbox 发布
└── odom
    └── base_footprint      robot_localization 发布
        └── base_link       car_model_urdf 发布
            ├── left_wheel_link
            ├── right_wheel_link
            ├── front_caster_link
            └── laser_frame
```

加载已有地图导航时，`map → odom` 改由 AMCL 发布。RViz 的 Fixed Frame 使用 `map`。底盘节点根据左右轮累计里程发布原始 `/wheel/odom`，同时发布 `/imu/data`；`robot_localization` 融合两者后发布最终 `/odom` 和唯一的 `odom → base_footprint`。`/joint_states` 中的左右轮角度用于显示车轮转动。

雷达默认安装位姿暂定为：

```text
X = 0.05 m
Y = 0.00 m
Z = 0.055 m（雷达圆柱中心；底面刚好贴住底盘上表面）
```

实际安装后应测量并修改。导航系统只依赖 `/scan` 和雷达坐标系，因此更换雷达驱动不会影响其他功能包。

## 7. 运动学设计

URDF 已知参数：

```text
车轮半径 r = 0.024 m
左右轮中心距 L = 0.150 m
左轮中心 Y = +0.075 m
右轮中心 Y = -0.075 m
```

根据 `/cmd_vel` 中的车体线速度 `v` 和角速度 `w`：

```text
左轮目标速度 = v - w × L / 2
右轮目标速度 = v + w × L / 2
```

里程计优先使用下位机回传的左右轮累计里程差计算，避免 ROS 节点定时周期抖动影响积分：

```text
Δs_left  = 当前左轮累计里程 - 上次左轮累计里程
Δs_right = 当前右轮累计里程 - 上次右轮累计里程
Δs       = (Δs_right + Δs_left) / 2
Δθ       = (Δs_right - Δs_left) / L
```

URDF、Xacro、`car_base_driver` 默认参数和所有导航配置必须统一使用 `L = 0.150 m`。修改实车轮距时也必须同时修改模型与底盘节点参数，避免 RViz 模型尺寸、速度换算和里程计旋转角度不一致。

## 8. 安全与异常处理

- 串口节点固定频率发送最新控制指令。
- 超过设定时间未收到新的 `/cmd_vel` 时，自动发送停车指令。
- 节点退出前发送停车指令。
- 串口断开时持续尝试重新连接，并在未连接状态下保持停车。
- 对左右轮目标速度进行限幅。
- 丢弃格式错误、字段数量错误或包含非数值内容的遥测帧。
- 收到下位机累计里程跳变时不直接积分异常值。
- 建图与导航不能同时向同一个底盘发布互相冲突的控制命令。

## 9. 验收标准

1. 树莓派能够稳定读取下位机遥测并发布 `/wheel/odom` 与 `/imu/data`，EKF 能发布 `/odom` 和 `odom → base_footprint`。
2. 虚拟机能够查看树莓派发布的 ROS 2 话题。
3. 键盘按键能够控制真实小车，并在超时或终止节点后停车。
4. RViz 中的模型能够跟随真实小车同步运动，左右轮能够转动。
5. C1 的 `/scan` 能正确叠加在机器人模型上。
6. `slam_toolbox` 能生成地图并保存。
7. Nav2 能加载地图并完成定位、规划和避障。
8. 输入 `x y` 后按 Enter，终端能够显示目标执行成功、失败或取消结果。
9. URDF 与 Xacro 展开的几何尺寸一致，左右轮中心距离均为 `0.150 m`。

---

## 10. 开发环境准备

本教程假设树莓派和虚拟机均使用 Ubuntu 22.04 与 ROS 2 Humble，工作空间均为 `~/Robot_Car`。

### 10.1 安装公共依赖

树莓派执行：

```bash
sudo apt update
sudo apt install -y \
  python3-colcon-common-extensions \
  python3-serial \
  liburdfdom-tools \
  ros-humble-xacro \
  ros-humble-robot-state-publisher \
  ros-humble-joint-state-publisher \
  ros-humble-robot-localization \
  ros-humble-slam-toolbox \
  ros-humble-navigation2 \
  ros-humble-nav2-bringup \
  ros-humble-rmw-cyclonedds-cpp
```

虚拟机执行：

```bash
sudo apt update
sudo apt install -y \
  python3-colcon-common-extensions \
  ros-humble-rviz2 \
  ros-humble-teleop-twist-keyboard \
  ros-humble-navigation2 \
  ros-humble-rmw-cyclonedds-cpp
```

两端创建工作空间：

```bash
mkdir -p ~/Robot_Car/src
cd ~/Robot_Car/src
```

串口用户权限：

```bash
sudo usermod -aG dialout "$USER"
```

执行后注销并重新登录。不要长期使用 `sudo ros2 ...` 运行节点。

---

## 11. 功能包一：car_model_urdf

### 11.1 功能

该包负责保存小车 URDF/Xacro、机器人固定结构和 RViz 模型配置。实际建图或导航时，`robot_state_publisher` 在树莓派运行；虚拟机只订阅 TF 与 `/robot_description`，不能再次启动第二个同名 TF 发布者。

关键尺寸：

```text
底盘：0.195 × 0.128 × 0.035 m
驱动轮半径：0.024 m
驱动轮宽度：0.0192 m
左右轮中心距离：0.150 m
左右轮中心 Y：+0.075 m、-0.075 m
前万向轮半径：0.0125 m
```

### 11.2 创建命令

如果已经存在该功能包，不要重复创建，只需按本章修改其中内容。

```bash
cd ~/Robot_Car/src
ros2 pkg create car_model_urdf --build-type ament_cmake
```

### 11.3 完整文件结构

```text
car_model_urdf/
├── CMakeLists.txt
├── package.xml
├── config/
│   └── display_model.rviz
├── launch/
│   ├── description.launch.py
│   ├── display_urdf.launch.py
│   └── display_xacro.launch.py
└── urdf/
    ├── car_model.urdf
    └── car_model.urdf.xacro
```

### 11.4 package.xml

路径：`car_model_urdf/package.xml`

```xml
<?xml version="1.0" encoding="UTF-8"?>
<?xml-model href="http://download.ros.org/schema/package_format3.xsd"
             schematypens="http://www.w3.org/2001/XMLSchema"?>
<package format="3">
  <name>car_model_urdf</name>
  <version>0.0.1</version>
  <description>两轮差速导航小车的机器人模型</description>
  <maintainer email="user@example.com">user</maintainer>
  <license>Apache-2.0</license>

  <buildtool_depend>ament_cmake</buildtool_depend>

  <exec_depend>launch</exec_depend>
  <exec_depend>launch_ros</exec_depend>
  <exec_depend>robot_state_publisher</exec_depend>
  <exec_depend>joint_state_publisher</exec_depend>
  <exec_depend>rviz2</exec_depend>
  <exec_depend>xacro</exec_depend>

  <test_depend>ament_lint_auto</test_depend>
  <test_depend>ament_lint_common</test_depend>

  <export>
    <build_type>ament_cmake</build_type>
  </export>
</package>
```

### 11.5 CMakeLists.txt

路径：`car_model_urdf/CMakeLists.txt`

```cmake
cmake_minimum_required(VERSION 3.8)
project(car_model_urdf)

find_package(ament_cmake REQUIRED)

install(
  DIRECTORY config launch urdf
  DESTINATION share/${PROJECT_NAME}
)

if(BUILD_TESTING)
  find_package(ament_lint_auto REQUIRED)
  ament_lint_auto_find_test_dependencies()
endif()

ament_package()
```

### 11.6 完整 Xacro

路径：`car_model_urdf/urdf/car_model.urdf.xacro`

```xml
<?xml version="1.0" encoding="UTF-8"?>
<robot name="two_wheel_diff_car"
       xmlns:xacro="http://www.ros.org/wiki/xacro">

  <!-- 坐标约定：X 向前，Y 向左，Z 向上 -->

  <xacro:property name="pi" value="3.141592653589793"/>

  <xacro:property name="footprint_radius" value="0.001"/>

  <xacro:property name="chassis_length" value="0.195"/>
  <xacro:property name="chassis_width" value="0.128"/>
  <xacro:property name="chassis_height" value="0.035"/>
  <xacro:property name="chassis_mass" value="1.0"/>

  <xacro:property name="wheel_radius" value="0.024"/>
  <xacro:property name="wheel_width" value="0.0192"/>
  <xacro:property name="wheel_mass" value="0.12"/>
  <xacro:property name="wheel_x" value="-0.070"/>
  <!-- 左右轮中心距离为 0.150 m，因此两侧 Y 坐标为 ±0.075 m -->
  <xacro:property name="wheel_y" value="0.075"/>

  <xacro:property name="caster_radius" value="0.0125"/>
  <xacro:property name="caster_mass" value="0.03"/>
  <xacro:property name="caster_x" value="0.075"/>

  <xacro:property name="laser_x" value="0.05"/>
  <xacro:property name="laser_y" value="0.0"/>
  <xacro:property name="laser_radius" value="0.028"/>
  <xacro:property name="laser_height" value="0.040"/>
  <!-- 雷达中心高度 = 底盘上表面高度 + 雷达高度的一半 -->
  <xacro:property name="laser_z" value="${chassis_height + laser_height / 2.0}"/>
  <xacro:property name="laser_mass" value="0.10"/>

  <material name="black">
    <color rgba="0.08 0.08 0.08 1"/>
  </material>
  <material name="gray">
    <color rgba="0.45 0.45 0.45 1"/>
  </material>
  <material name="blue">
    <color rgba="0.05 0.25 0.85 1"/>
  </material>
  <material name="red">
    <color rgba="0.90 0.05 0.05 1"/>
  </material>
  <material name="orange">
    <color rgba="0.95 0.45 0.05 1"/>
  </material>

  <xacro:macro name="box_inertial" params="mass x y z origin_xyz">
    <inertial>
      <origin xyz="${origin_xyz}" rpy="0 0 0"/>
      <mass value="${mass}"/>
      <inertia
        ixx="${mass * (y*y + z*z) / 12.0}"
        ixy="0" ixz="0"
        iyy="${mass * (x*x + z*z) / 12.0}"
        iyz="0"
        izz="${mass * (x*x + y*y) / 12.0}"/>
    </inertial>
  </xacro:macro>

  <xacro:macro name="y_cylinder_inertial" params="mass radius length">
    <inertial>
      <origin xyz="0 0 0" rpy="0 0 0"/>
      <mass value="${mass}"/>
      <inertia
        ixx="${mass * (3.0*radius*radius + length*length) / 12.0}"
        ixy="0" ixz="0"
        iyy="${mass * radius*radius / 2.0}"
        iyz="0"
        izz="${mass * (3.0*radius*radius + length*length) / 12.0}"/>
    </inertial>
  </xacro:macro>

  <xacro:macro name="z_cylinder_inertial" params="mass radius length">
    <inertial>
      <origin xyz="0 0 0" rpy="0 0 0"/>
      <mass value="${mass}"/>
      <inertia
        ixx="${mass * (3.0*radius*radius + length*length) / 12.0}"
        ixy="0" ixz="0"
        iyy="${mass * (3.0*radius*radius + length*length) / 12.0}"
        iyz="0"
        izz="${mass * radius*radius / 2.0}"/>
    </inertial>
  </xacro:macro>

  <xacro:macro name="sphere_inertial" params="mass radius">
    <inertial>
      <origin xyz="0 0 0" rpy="0 0 0"/>
      <mass value="${mass}"/>
      <inertia
        ixx="${2.0 * mass * radius*radius / 5.0}"
        ixy="0" ixz="0"
        iyy="${2.0 * mass * radius*radius / 5.0}"
        iyz="0"
        izz="${2.0 * mass * radius*radius / 5.0}"/>
    </inertial>
  </xacro:macro>

  <!-- base_footprint 原点位于地面，极小球体放在原点上方 -->
  <link name="base_footprint">
    <visual>
      <origin xyz="0 0 ${footprint_radius}" rpy="0 0 0"/>
      <geometry>
        <sphere radius="${footprint_radius}"/>
      </geometry>
      <material name="red"/>
    </visual>
    <collision>
      <origin xyz="0 0 ${footprint_radius}" rpy="0 0 0"/>
      <geometry>
        <sphere radius="${footprint_radius}"/>
      </geometry>
    </collision>
  </link>

  <joint name="base_footprint_joint" type="fixed">
    <origin xyz="0 0 ${wheel_radius}" rpy="0 0 0"/>
    <parent link="base_footprint"/>
    <child link="base_link"/>
  </joint>

  <link name="base_link">
    <visual>
      <origin xyz="0 0 ${chassis_height / 2.0}" rpy="0 0 0"/>
      <geometry>
        <box size="${chassis_length} ${chassis_width} ${chassis_height}"/>
      </geometry>
      <material name="black"/>
    </visual>
    <collision>
      <origin xyz="0 0 ${chassis_height / 2.0}" rpy="0 0 0"/>
      <geometry>
        <box size="${chassis_length} ${chassis_width} ${chassis_height}"/>
      </geometry>
    </collision>
    <xacro:box_inertial
      mass="${chassis_mass}"
      x="${chassis_length}"
      y="${chassis_width}"
      z="${chassis_height}"
      origin_xyz="0 0 ${chassis_height / 2.0}"/>
  </link>

  <xacro:macro name="drive_wheel" params="prefix y_offset">
    <link name="${prefix}_wheel_link">
      <visual>
        <origin xyz="0 0 0" rpy="${pi / 2.0} 0 0"/>
        <geometry>
          <cylinder radius="${wheel_radius}" length="${wheel_width}"/>
        </geometry>
        <material name="gray"/>
      </visual>
      <collision>
        <origin xyz="0 0 0" rpy="${pi / 2.0} 0 0"/>
        <geometry>
          <cylinder radius="${wheel_radius}" length="${wheel_width}"/>
        </geometry>
      </collision>
      <xacro:y_cylinder_inertial
        mass="${wheel_mass}"
        radius="${wheel_radius}"
        length="${wheel_width}"/>
    </link>

    <joint name="${prefix}_wheel_joint" type="continuous">
      <origin xyz="${wheel_x} ${y_offset} 0" rpy="0 0 0"/>
      <parent link="base_link"/>
      <child link="${prefix}_wheel_link"/>
      <axis xyz="0 1 0"/>
      <dynamics damping="0.05" friction="0.02"/>
    </joint>
  </xacro:macro>

  <xacro:drive_wheel prefix="left" y_offset="${wheel_y}"/>
  <xacro:drive_wheel prefix="right" y_offset="${-wheel_y}"/>

  <link name="front_caster_link">
    <visual>
      <origin xyz="0 0 0" rpy="0 0 0"/>
      <geometry>
        <sphere radius="${caster_radius}"/>
      </geometry>
      <material name="blue"/>
    </visual>
    <collision>
      <origin xyz="0 0 0" rpy="0 0 0"/>
      <geometry>
        <sphere radius="${caster_radius}"/>
      </geometry>
    </collision>
    <xacro:sphere_inertial mass="${caster_mass}" radius="${caster_radius}"/>
  </link>

  <joint name="front_caster_joint" type="fixed">
    <origin
      xyz="${caster_x} 0 ${caster_radius - wheel_radius}"
      rpy="0 0 0"/>
    <parent link="base_link"/>
    <child link="front_caster_link"/>
  </joint>

  <!-- 雷达坐标原点位于扫描平面，实际安装后修改 laser_x/y/z -->
  <link name="laser_frame">
    <visual>
      <origin xyz="0 0 0" rpy="0 0 0"/>
      <geometry>
        <cylinder radius="${laser_radius}" length="${laser_height}"/>
      </geometry>
      <material name="orange"/>
    </visual>
    <collision>
      <origin xyz="0 0 0" rpy="0 0 0"/>
      <geometry>
        <cylinder radius="${laser_radius}" length="${laser_height}"/>
      </geometry>
    </collision>
    <xacro:z_cylinder_inertial
      mass="${laser_mass}"
      radius="${laser_radius}"
      length="${laser_height}"/>
  </link>

  <joint name="laser_joint" type="fixed">
    <origin xyz="${laser_x} ${laser_y} ${laser_z}" rpy="0 0 0"/>
    <parent link="base_link"/>
    <child link="laser_frame"/>
  </joint>

</robot>
```

### 11.7 机器人描述启动文件

路径：`car_model_urdf/launch/description.launch.py`

该文件供整车启动文件调用，只启动 `robot_state_publisher`，不启动 RViz 和 `joint_state_publisher`。

```python
#!/usr/bin/env python3
from launch import LaunchDescription
from launch.actions import DeclareLaunchArgument
from launch.substitutions import Command, LaunchConfiguration
from launch_ros.actions import Node
from launch_ros.parameter_descriptions import ParameterValue
from launch_ros.substitutions import FindPackageShare
from launch.substitutions import FindExecutable, PathJoinSubstitution


def generate_launch_description():
    default_model = PathJoinSubstitution([
        FindPackageShare('car_model_urdf'),
        'urdf',
        'car_model.urdf.xacro',
    ])

    model_arg = DeclareLaunchArgument(
        'model',
        default_value=default_model,
        description='机器人 Xacro 文件路径',
    )

    use_sim_time_arg = DeclareLaunchArgument(
        'use_sim_time',
        default_value='false',
    )

    robot_description = ParameterValue(
        Command([
            FindExecutable(name='xacro'),
            ' ',
            LaunchConfiguration('model'),
        ]),
        value_type=str,
    )

    robot_state_publisher = Node(
        package='robot_state_publisher',
        executable='robot_state_publisher',
        output='screen',
        parameters=[{
            'robot_description': robot_description,
            'use_sim_time': LaunchConfiguration('use_sim_time'),
        }],
    )

    return LaunchDescription([
        model_arg,
        use_sim_time_arg,
        robot_state_publisher,
    ])
```

### 11.8 Xacro 单独显示启动文件

路径：`car_model_urdf/launch/display_xacro.launch.py`

```python
#!/usr/bin/env python3
from launch import LaunchDescription
from launch.actions import DeclareLaunchArgument
from launch.substitutions import Command, LaunchConfiguration
from launch_ros.actions import Node
from launch_ros.parameter_descriptions import ParameterValue
from launch_ros.substitutions import FindPackageShare
from launch.substitutions import FindExecutable, PathJoinSubstitution


def generate_launch_description():
    model = PathJoinSubstitution([
        FindPackageShare('car_model_urdf'),
        'urdf',
        'car_model.urdf.xacro',
    ])
    rviz_config = PathJoinSubstitution([
        FindPackageShare('car_model_urdf'),
        'config',
        'display_model.rviz',
    ])

    use_sim_time_arg = DeclareLaunchArgument(
        'use_sim_time',
        default_value='false',
    )

    robot_description = ParameterValue(
        Command([FindExecutable(name='xacro'), ' ', model]),
        value_type=str,
    )

    return LaunchDescription([
        use_sim_time_arg,
        Node(
            package='robot_state_publisher',
            executable='robot_state_publisher',
            output='screen',
            parameters=[{
                'robot_description': robot_description,
                'use_sim_time': LaunchConfiguration('use_sim_time'),
            }],
        ),
        Node(
            package='joint_state_publisher',
            executable='joint_state_publisher',
            output='screen',
        ),
        Node(
            package='rviz2',
            executable='rviz2',
            arguments=['-d', rviz_config],
            output='screen',
        ),
    ])
```

### 11.9 URDF 单独显示启动文件

路径：`car_model_urdf/launch/display_urdf.launch.py`

```python
#!/usr/bin/env python3
from launch import LaunchDescription
from launch.substitutions import Command
from launch_ros.actions import Node
from launch_ros.parameter_descriptions import ParameterValue
from launch_ros.substitutions import FindPackageShare
from launch.substitutions import FindExecutable, PathJoinSubstitution


def generate_launch_description():
    model = PathJoinSubstitution([
        FindPackageShare('car_model_urdf'),
        'urdf',
        'car_model.urdf',
    ])
    rviz_config = PathJoinSubstitution([
        FindPackageShare('car_model_urdf'),
        'config',
        'display_model.rviz',
    ])

    robot_description = ParameterValue(
        Command([FindExecutable(name='cat'), ' ', model]),
        value_type=str,
    )

    return LaunchDescription([
        Node(
            package='robot_state_publisher',
            executable='robot_state_publisher',
            output='screen',
            parameters=[{'robot_description': robot_description}],
        ),
        Node(
            package='joint_state_publisher',
            executable='joint_state_publisher',
            output='screen',
        ),
        Node(
            package='rviz2',
            executable='rviz2',
            arguments=['-d', rviz_config],
            output='screen',
        ),
    ])
```

### 11.10 模型 RViz 配置

路径：`car_model_urdf/config/display_model.rviz`

```yaml
Panels:
  - Class: rviz_common/Displays
    Name: Displays
  - Class: rviz_common/Views
    Name: Views
Visualization Manager:
  Class: ""
  Displays:
    - Alpha: 0.5
      Cell Size: 1
      Class: rviz_default_plugins/Grid
      Color: 160; 160; 164
      Enabled: true
      Name: Grid
      Plane: XY
    - Class: rviz_default_plugins/RobotModel
      Description Source: Topic
      Description Topic:
        Durability Policy: Transient Local
        Reliability Policy: Reliable
        Value: /robot_description
      Enabled: true
      Name: RobotModel
      Visual Enabled: true
      Collision Enabled: false
    - Class: rviz_default_plugins/TF
      Enabled: true
      Name: TF
  Global Options:
    Background Color: 48; 48; 48
    Fixed Frame: base_footprint
    Frame Rate: 30
  Name: root
  Tools:
    - Class: rviz_default_plugins/Interact
    - Class: rviz_default_plugins/MoveCamera
    - Class: rviz_default_plugins/Select
  Views:
    Current:
      Class: rviz_default_plugins/Orbit
      Distance: 1
      Focal Point:
        X: 0
        Y: 0
        Z: 0
      Name: Current View
      Pitch: 0.55
      Yaw: 0.78
Window Geometry:
  Height: 800
  Width: 1200
```

如需查看碰撞模型，在 RViz 的 RobotModel 属性中关闭 `Visual Enabled`，再打开 `Collision Enabled`。

### 11.11 完整 URDF

路径：`car_model_urdf/urdf/car_model.urdf`

```xml
<?xml version="1.0" encoding="UTF-8"?>
<robot name="two_wheel_diff_car">

  <!-- 坐标约定：X 向前，Y 向左，Z 向上 -->

  <material name="black"><color rgba="0.08 0.08 0.08 1"/></material>
  <material name="gray"><color rgba="0.45 0.45 0.45 1"/></material>
  <material name="blue"><color rgba="0.05 0.25 0.85 1"/></material>
  <material name="red"><color rgba="0.90 0.05 0.05 1"/></material>
  <material name="orange"><color rgba="0.95 0.45 0.05 1"/></material>

  <link name="base_footprint">
    <visual>
      <origin xyz="0 0 0.001" rpy="0 0 0"/>
      <geometry><sphere radius="0.001"/></geometry>
      <material name="red"/>
    </visual>
    <collision>
      <origin xyz="0 0 0.001" rpy="0 0 0"/>
      <geometry><sphere radius="0.001"/></geometry>
    </collision>
  </link>

  <joint name="base_footprint_joint" type="fixed">
    <origin xyz="0 0 0.024" rpy="0 0 0"/>
    <parent link="base_footprint"/>
    <child link="base_link"/>
  </joint>

  <link name="base_link">
    <visual>
      <origin xyz="0 0 0.0175" rpy="0 0 0"/>
      <geometry><box size="0.195 0.128 0.035"/></geometry>
      <material name="black"/>
    </visual>
    <collision>
      <origin xyz="0 0 0.0175" rpy="0 0 0"/>
      <geometry><box size="0.195 0.128 0.035"/></geometry>
    </collision>
    <inertial>
      <origin xyz="0 0 0.0175" rpy="0 0 0"/>
      <mass value="1.0"/>
      <inertia ixx="0.0014674167" ixy="0" ixz="0"
               iyy="0.0032708333" iyz="0"
               izz="0.0045340833"/>
    </inertial>
  </link>

  <link name="left_wheel_link">
    <visual>
      <origin xyz="0 0 0" rpy="1.57079632679 0 0"/>
      <geometry><cylinder radius="0.024" length="0.0192"/></geometry>
      <material name="gray"/>
    </visual>
    <collision>
      <origin xyz="0 0 0" rpy="1.57079632679 0 0"/>
      <geometry><cylinder radius="0.024" length="0.0192"/></geometry>
    </collision>
    <inertial>
      <origin xyz="0 0 0" rpy="0 0 0"/>
      <mass value="0.12"/>
      <inertia ixx="0.0000209664" ixy="0" ixz="0"
               iyy="0.00003456" iyz="0"
               izz="0.0000209664"/>
    </inertial>
  </link>

  <joint name="left_wheel_joint" type="continuous">
    <origin xyz="-0.070 0.075 0" rpy="0 0 0"/>
    <parent link="base_link"/>
    <child link="left_wheel_link"/>
    <axis xyz="0 1 0"/>
    <dynamics damping="0.05" friction="0.02"/>
  </joint>

  <link name="right_wheel_link">
    <visual>
      <origin xyz="0 0 0" rpy="1.57079632679 0 0"/>
      <geometry><cylinder radius="0.024" length="0.0192"/></geometry>
      <material name="gray"/>
    </visual>
    <collision>
      <origin xyz="0 0 0" rpy="1.57079632679 0 0"/>
      <geometry><cylinder radius="0.024" length="0.0192"/></geometry>
    </collision>
    <inertial>
      <origin xyz="0 0 0" rpy="0 0 0"/>
      <mass value="0.12"/>
      <inertia ixx="0.0000209664" ixy="0" ixz="0"
               iyy="0.00003456" iyz="0"
               izz="0.0000209664"/>
    </inertial>
  </link>

  <joint name="right_wheel_joint" type="continuous">
    <origin xyz="-0.070 -0.075 0" rpy="0 0 0"/>
    <parent link="base_link"/>
    <child link="right_wheel_link"/>
    <axis xyz="0 1 0"/>
    <dynamics damping="0.05" friction="0.02"/>
  </joint>

  <link name="front_caster_link">
    <visual>
      <origin xyz="0 0 0" rpy="0 0 0"/>
      <geometry><sphere radius="0.0125"/></geometry>
      <material name="blue"/>
    </visual>
    <collision>
      <origin xyz="0 0 0" rpy="0 0 0"/>
      <geometry><sphere radius="0.0125"/></geometry>
    </collision>
    <inertial>
      <origin xyz="0 0 0" rpy="0 0 0"/>
      <mass value="0.03"/>
      <inertia ixx="0.000001875" ixy="0" ixz="0"
               iyy="0.000001875" iyz="0"
               izz="0.000001875"/>
    </inertial>
  </link>

  <joint name="front_caster_joint" type="fixed">
    <origin xyz="0.075 0 -0.0115" rpy="0 0 0"/>
    <parent link="base_link"/>
    <child link="front_caster_link"/>
  </joint>

  <link name="laser_frame">
    <visual>
      <origin xyz="0 0 0" rpy="0 0 0"/>
      <geometry><cylinder radius="0.028" length="0.040"/></geometry>
      <material name="orange"/>
    </visual>
    <collision>
      <origin xyz="0 0 0" rpy="0 0 0"/>
      <geometry><cylinder radius="0.028" length="0.040"/></geometry>
    </collision>
    <inertial>
      <origin xyz="0 0 0" rpy="0 0 0"/>
      <mass value="0.10"/>
      <inertia ixx="0.0000329333" ixy="0" ixz="0"
               iyy="0.0000329333" iyz="0"
               izz="0.0000392"/>
    </inertial>
  </link>

  <joint name="laser_joint" type="fixed">
    <!-- 0.055 = 0.035 + 0.040 / 2，雷达底面贴住底盘上表面 -->
    <origin xyz="0.05 0 0.055" rpy="0 0 0"/>
    <parent link="base_link"/>
    <child link="laser_frame"/>
  </joint>

</robot>
```

### 11.12 编译与验证

```bash
cd ~/Robot_Car
source /opt/ros/humble/setup.bash
colcon build --symlink-install --packages-select car_model_urdf
source install/setup.bash
```

检查 Xacro 与 URDF：

```bash
xacro ~/Robot_Car/src/car_model_urdf/urdf/car_model.urdf.xacro \
  -o /tmp/car_model_from_xacro.urdf
check_urdf /tmp/car_model_from_xacro.urdf
check_urdf ~/Robot_Car/src/car_model_urdf/urdf/car_model.urdf
```

分别显示两版模型：

```bash
ros2 launch car_model_urdf display_xacro.launch.py
```

```bash
ros2 launch car_model_urdf display_urdf.launch.py
```

两版只能选择一个启动，不要同时运行。

---

## 12. 功能包二：car_base_driver

### 12.1 功能与数据流

该包在树莓派运行，负责：

- 订阅 `/cmd_vel`。
- 使用轮距 `0.150 m` 将车体速度换算为左右轮速度。
- 通过 `/dev/ttyS3`、921600 baud 与 STM32 通信。
- 发布原始轮速里程计 `/wheel/odom`、`/imu/data` 和 `/joint_states`。
- 默认不发布 `odom → base_footprint`，该 TF 由第 14 章的 EKF 唯一发布。
- 控制超时、串口断开或节点退出时停车。

### 12.2 创建命令

```bash
cd ~/Robot_Car/src
ros2 pkg create car_base_driver \
  --build-type ament_python \
  --dependencies rclpy geometry_msgs nav_msgs sensor_msgs tf2_ros
```

### 12.3 完整文件结构

```text
car_base_driver/
├── package.xml
├── setup.py
├── setup.cfg
├── resource/
│   └── car_base_driver
├── config/
│   └── base_driver.yaml
├── launch/
│   └── base_driver.launch.py
├── car_base_driver/
│   ├── __init__.py
│   ├── kinematics.py
│   └── serial_driver.py
└── test/
    └── test_kinematics.py
```

`resource/car_base_driver` 与 `car_base_driver/__init__.py` 都是空文件，但必须创建。

### 12.4 package.xml

路径：`car_base_driver/package.xml`

```xml
<?xml version="1.0" encoding="UTF-8"?>
<?xml-model href="http://download.ros.org/schema/package_format3.xsd"
             schematypens="http://www.w3.org/2001/XMLSchema"?>
<package format="3">
  <name>car_base_driver</name>
  <version>0.0.1</version>
  <description>导航小车串口底盘驱动</description>
  <maintainer email="user@example.com">user</maintainer>
  <license>Apache-2.0</license>

  <buildtool_depend>ament_python</buildtool_depend>

  <depend>rclpy</depend>
  <depend>geometry_msgs</depend>
  <depend>nav_msgs</depend>
  <depend>sensor_msgs</depend>
  <depend>tf2_ros</depend>
  <exec_depend>python3-serial</exec_depend>

  <test_depend>python3-pytest</test_depend>
  <test_depend>ament_pytest</test_depend>

  <export>
    <build_type>ament_python</build_type>
  </export>
</package>
```

### 12.5 setup.py

路径：`car_base_driver/setup.py`

```python
from glob import glob
import os
from setuptools import find_packages, setup


package_name = 'car_base_driver'


setup(
    name=package_name,
    version='0.0.1',
    packages=find_packages(exclude=['test']),
    data_files=[
        (
            'share/ament_index/resource_index/packages',
            ['resource/' + package_name],
        ),
        ('share/' + package_name, ['package.xml']),
        (
            os.path.join('share', package_name, 'launch'),
            glob('launch/*.launch.py'),
        ),
        (
            os.path.join('share', package_name, 'config'),
            glob('config/*.yaml'),
        ),
    ],
    install_requires=['setuptools'],
    zip_safe=True,
    maintainer='user',
    maintainer_email='user@example.com',
    description='导航小车串口底盘驱动',
    license='Apache-2.0',
    tests_require=['pytest'],
    entry_points={
        'console_scripts': [
            'serial_driver = car_base_driver.serial_driver:main',
        ],
    },
)
```

### 12.6 setup.cfg

路径：`car_base_driver/setup.cfg`

```ini
[develop]
script_dir=$base/lib/car_base_driver

[install]
install_scripts=$base/lib/car_base_driver
```

### 12.7 先创建运动学测试

路径：`car_base_driver/test/test_kinematics.py`

```python
import math

from car_base_driver.kinematics import (
    encode_wheel_command,
    integrate_differential_drive,
    parse_telemetry,
    stop_command,
    twist_to_wheel_speeds,
)


def test_pure_rotation_uses_150_mm_track_width():
    left, right = twist_to_wheel_speeds(
        linear=0.0,
        angular=1.0,
        wheel_separation=0.150,
        max_wheel_speed=1.0,
    )
    assert math.isclose(left, -0.075)
    assert math.isclose(right, 0.075)


def test_command_contains_absolute_speeds_and_direction_bits():
    command = encode_wheel_command(-0.2, 0.15)
    assert command == '0.200,0.150,0,1,'


def test_stop_command_uses_zero_speed_and_zero_direction():
    assert stop_command() == '0.000,0.000,0,0,'


def test_parse_complete_telemetry_frame():
    frame = (
        'IMU:0.1,0.2,0.3,1,2,3,4,5,6;'
        'Car_data:0.20,0.21,1.20,1.21'
    )
    telemetry = parse_telemetry(frame)
    assert telemetry.accel == (0.1, 0.2, 0.3)
    assert telemetry.gyro == (1.0, 2.0, 3.0)
    assert telemetry.angle == (4.0, 5.0, 6.0)
    assert telemetry.left_speed == 0.20
    assert telemetry.right_distance == 1.21


def test_equal_wheel_distance_moves_straight():
    x, y, yaw = integrate_differential_drive(
        x=0.0,
        y=0.0,
        yaw=0.0,
        left_delta=0.10,
        right_delta=0.10,
        wheel_separation=0.150,
    )
    assert math.isclose(x, 0.10)
    assert math.isclose(y, 0.0)
    assert math.isclose(yaw, 0.0)


def test_opposite_wheel_distance_rotates_one_radian():
    x, y, yaw = integrate_differential_drive(
        x=0.0,
        y=0.0,
        yaw=0.0,
        left_delta=-0.075,
        right_delta=0.075,
        wheel_separation=0.150,
    )
    assert math.isclose(x, 0.0, abs_tol=1e-9)
    assert math.isclose(y, 0.0, abs_tol=1e-9)
    assert math.isclose(yaw, 1.0)
```

首次运行测试时，因为 `kinematics.py` 尚未创建，测试应失败：

```bash
cd ~/Robot_Car
source /opt/ros/humble/setup.bash
colcon test --packages-select car_base_driver
```

### 12.8 串口协议与差速运动学

路径：`car_base_driver/car_base_driver/kinematics.py`

```python
from dataclasses import dataclass
import math
from typing import Tuple


@dataclass(frozen=True)
class Telemetry:
    accel: Tuple[float, float, float]
    gyro: Tuple[float, float, float]
    angle: Tuple[float, float, float]
    left_speed: float
    right_speed: float
    left_distance: float
    right_distance: float


def clamp(value: float, minimum: float, maximum: float) -> float:
    return max(minimum, min(maximum, value))


def twist_to_wheel_speeds(
    linear: float,
    angular: float,
    wheel_separation: float,
    max_wheel_speed: float,
) -> Tuple[float, float]:
    if wheel_separation <= 0.0:
        raise ValueError('wheel_separation must be positive')
    if max_wheel_speed <= 0.0:
        raise ValueError('max_wheel_speed must be positive')

    half_track = wheel_separation / 2.0
    left = linear - angular * half_track
    right = linear + angular * half_track

    left = clamp(left, -max_wheel_speed, max_wheel_speed)
    right = clamp(right, -max_wheel_speed, max_wheel_speed)
    return left, right


def encode_wheel_command(left_speed: float, right_speed: float) -> str:
    left_direction = 1 if left_speed >= 0.0 else 0
    right_direction = 1 if right_speed >= 0.0 else 0
    return (
        f'{abs(left_speed):.3f},'
        f'{abs(right_speed):.3f},'
        f'{left_direction},{right_direction},'
    )


def stop_command() -> str:
    return '0.000,0.000,0,0,'


def parse_telemetry(line: str) -> Telemetry:
    text = line.strip()
    if not text.startswith('IMU:'):
        raise ValueError('telemetry must start with IMU:')
    if ';Car_data:' not in text:
        raise ValueError('telemetry is missing Car_data')

    imu_part, car_part = text.split(';Car_data:', 1)
    imu_values = [
        float(value)
        for value in imu_part.removeprefix('IMU:').split(',')
    ]
    car_values = [float(value) for value in car_part.split(',')]

    if len(imu_values) != 9:
        raise ValueError('IMU must contain 9 values')
    if len(car_values) != 4:
        raise ValueError('Car_data must contain 4 values')

    return Telemetry(
        accel=tuple(imu_values[0:3]),
        gyro=tuple(imu_values[3:6]),
        angle=tuple(imu_values[6:9]),
        left_speed=car_values[0],
        right_speed=car_values[1],
        left_distance=car_values[2],
        right_distance=car_values[3],
    )


def normalize_angle(angle: float) -> float:
    return math.atan2(math.sin(angle), math.cos(angle))


def integrate_differential_drive(
    x: float,
    y: float,
    yaw: float,
    left_delta: float,
    right_delta: float,
    wheel_separation: float,
) -> Tuple[float, float, float]:
    if wheel_separation <= 0.0:
        raise ValueError('wheel_separation must be positive')

    center_delta = (right_delta + left_delta) / 2.0
    yaw_delta = (right_delta - left_delta) / wheel_separation
    middle_yaw = yaw + yaw_delta / 2.0

    x += center_delta * math.cos(middle_yaw)
    y += center_delta * math.sin(middle_yaw)
    yaw = normalize_angle(yaw + yaw_delta)
    return x, y, yaw


def quaternion_from_rpy(
    roll: float,
    pitch: float,
    yaw: float,
) -> Tuple[float, float, float, float]:
    cr = math.cos(roll * 0.5)
    sr = math.sin(roll * 0.5)
    cp = math.cos(pitch * 0.5)
    sp = math.sin(pitch * 0.5)
    cy = math.cos(yaw * 0.5)
    sy = math.sin(yaw * 0.5)

    qx = sr * cp * cy - cr * sp * sy
    qy = cr * sp * cy + sr * cp * sy
    qz = cr * cp * sy - sr * sp * cy
    qw = cr * cp * cy + sr * sp * sy
    return qx, qy, qz, qw
```

### 12.9 ROS 2 串口底盘节点

路径：`car_base_driver/car_base_driver/serial_driver.py`

```python
#!/usr/bin/env python3
import math
import time
from typing import Optional

from geometry_msgs.msg import TransformStamped, Twist
from nav_msgs.msg import Odometry
import rclpy
from rclpy.node import Node
from rclpy.qos import qos_profile_sensor_data
from sensor_msgs.msg import Imu, JointState
import serial
from tf2_ros import TransformBroadcaster

from car_base_driver.kinematics import (
    encode_wheel_command,
    integrate_differential_drive,
    parse_telemetry,
    quaternion_from_rpy,
    stop_command,
    twist_to_wheel_speeds,
)


class SerialDriver(Node):
    def __init__(self) -> None:
        super().__init__('car_base_driver')

        self.declare_parameter('port', '/dev/ttyS3')
        self.declare_parameter('baudrate', 921600)
        self.declare_parameter('send_rate', 20.0)
        self.declare_parameter('reconnect_interval', 2.0)
        self.declare_parameter('cmd_vel_timeout', 0.5)
        self.declare_parameter('wheel_separation', 0.150)
        self.declare_parameter('wheel_radius', 0.024)
        self.declare_parameter('max_wheel_speed', 0.8)
        self.declare_parameter('distance_jump_threshold', 0.20)
        self.declare_parameter('left_command_sign', 1.0)
        self.declare_parameter('right_command_sign', 1.0)
        self.declare_parameter('left_feedback_sign', 1.0)
        self.declare_parameter('right_feedback_sign', 1.0)
        self.declare_parameter('acceleration_scale', 9.80665)
        self.declare_parameter('gyro_scale', math.pi / 180.0)
        self.declare_parameter('angle_scale', math.pi / 180.0)
        self.declare_parameter('odom_frame', 'odom')
        self.declare_parameter('base_frame', 'base_footprint')
        self.declare_parameter('imu_frame', 'base_link')
        self.declare_parameter('odom_topic', '/wheel/odom')
        self.declare_parameter('publish_odom_tf', False)

        self.port = str(self.get_parameter('port').value)
        self.baudrate = int(self.get_parameter('baudrate').value)
        self.send_rate = float(self.get_parameter('send_rate').value)
        self.reconnect_interval = float(
            self.get_parameter('reconnect_interval').value
        )
        self.cmd_vel_timeout = float(
            self.get_parameter('cmd_vel_timeout').value
        )
        self.wheel_separation = float(
            self.get_parameter('wheel_separation').value
        )
        self.wheel_radius = float(
            self.get_parameter('wheel_radius').value
        )
        self.max_wheel_speed = float(
            self.get_parameter('max_wheel_speed').value
        )
        self.distance_jump_threshold = float(
            self.get_parameter('distance_jump_threshold').value
        )
        self.left_command_sign = float(
            self.get_parameter('left_command_sign').value
        )
        self.right_command_sign = float(
            self.get_parameter('right_command_sign').value
        )
        self.left_feedback_sign = float(
            self.get_parameter('left_feedback_sign').value
        )
        self.right_feedback_sign = float(
            self.get_parameter('right_feedback_sign').value
        )
        self.acceleration_scale = float(
            self.get_parameter('acceleration_scale').value
        )
        self.gyro_scale = float(
            self.get_parameter('gyro_scale').value
        )
        self.angle_scale = float(
            self.get_parameter('angle_scale').value
        )
        self.odom_frame = str(self.get_parameter('odom_frame').value)
        self.base_frame = str(self.get_parameter('base_frame').value)
        self.imu_frame = str(self.get_parameter('imu_frame').value)
        self.odom_topic = str(self.get_parameter('odom_topic').value)
        self.publish_odom_tf = bool(
            self.get_parameter('publish_odom_tf').value
        )

        if self.send_rate <= 0.0:
            raise ValueError('send_rate must be positive')
        if self.wheel_separation <= 0.0:
            raise ValueError('wheel_separation must be positive')
        if self.wheel_radius <= 0.0:
            raise ValueError('wheel_radius must be positive')

        self.serial_port: Optional[serial.Serial] = None
        self.rx_buffer = bytearray()
        self.next_reconnect_time = 0.0

        self.target_linear = 0.0
        self.target_angular = 0.0
        self.last_cmd_time = (
            time.monotonic() - self.cmd_vel_timeout - 1.0
        )

        self.x = 0.0
        self.y = 0.0
        self.yaw = 0.0
        self.previous_left_distance: Optional[float] = None
        self.previous_right_distance: Optional[float] = None

        self.cmd_subscription = self.create_subscription(
            Twist,
            '/cmd_vel',
            self.cmd_vel_callback,
            10,
        )
        self.odom_publisher = self.create_publisher(
            Odometry,
            self.odom_topic,
            20,
        )
        self.imu_publisher = self.create_publisher(
            Imu,
            '/imu/data',
            qos_profile_sensor_data,
        )
        self.joint_publisher = self.create_publisher(
            JointState,
            '/joint_states',
            20,
        )
        self.tf_broadcaster = TransformBroadcaster(self)

        self.control_timer = self.create_timer(
            1.0 / self.send_rate,
            self.control_cycle,
        )
        self.get_logger().info(
            f'底盘驱动已启动：{self.port} @ {self.baudrate}, '
            f'轮距={self.wheel_separation:.3f} m'
        )

    def cmd_vel_callback(self, message: Twist) -> None:
        self.target_linear = float(message.linear.x)
        self.target_angular = float(message.angular.z)
        self.last_cmd_time = time.monotonic()

    def ensure_serial_connected(self) -> None:
        if self.serial_port is not None:
            return

        now = time.monotonic()
        if now < self.next_reconnect_time:
            return

        try:
            self.serial_port = serial.Serial(
                port=self.port,
                baudrate=self.baudrate,
                timeout=0.0,
                write_timeout=0.02,
            )
            self.rx_buffer.clear()
            self.serial_port.write(stop_command().encode('ascii'))
            self.serial_port.flush()
            self.get_logger().info(f'串口已连接：{self.port}')
        except (serial.SerialException, OSError) as error:
            self.serial_port = None
            self.next_reconnect_time = now + self.reconnect_interval
            self.get_logger().error(f'打开串口失败：{error}')

    def disconnect_serial(self, reason: Exception) -> None:
        self.get_logger().error(f'串口通信中断：{reason}')
        if self.serial_port is not None:
            try:
                self.serial_port.close()
            except (serial.SerialException, OSError):
                pass
        self.serial_port = None
        self.rx_buffer.clear()
        self.next_reconnect_time = (
            time.monotonic() + self.reconnect_interval
        )

    def current_command(self) -> str:
        if (
            time.monotonic() - self.last_cmd_time
            > self.cmd_vel_timeout
        ):
            return stop_command()

        left, right = twist_to_wheel_speeds(
            linear=self.target_linear,
            angular=self.target_angular,
            wheel_separation=self.wheel_separation,
            max_wheel_speed=self.max_wheel_speed,
        )
        left *= self.left_command_sign
        right *= self.right_command_sign
        return encode_wheel_command(left, right)

    def control_cycle(self) -> None:
        self.ensure_serial_connected()
        if self.serial_port is None:
            return

        try:
            command = self.current_command()
            self.serial_port.write(command.encode('ascii'))
            self.read_available_serial_data()
        except (serial.SerialException, OSError) as error:
            self.disconnect_serial(error)

    def read_available_serial_data(self) -> None:
        if self.serial_port is None:
            return

        waiting = self.serial_port.in_waiting
        if waiting > 0:
            self.rx_buffer.extend(self.serial_port.read(waiting))

        if len(self.rx_buffer) > 8192:
            self.get_logger().warning('串口接收缓存过长，已清空')
            self.rx_buffer.clear()
            return

        while b'\n' in self.rx_buffer:
            raw_line, _, remainder = self.rx_buffer.partition(b'\n')
            self.rx_buffer = bytearray(remainder)
            line = self.decode_serial_line(raw_line.rstrip(b'\r'))
            if line:
                self.handle_telemetry_line(line)

    @staticmethod
    def decode_serial_line(data: bytes) -> str:
        try:
            return data.decode('utf-8').strip()
        except UnicodeDecodeError:
            return data.decode('gbk', errors='replace').strip()

    def handle_telemetry_line(self, line: str) -> None:
        try:
            data = parse_telemetry(line)
        except ValueError as error:
            self.get_logger().warning(
                f'丢弃无效遥测帧：{error}，原文：{line}'
            )
            return

        stamp = self.get_clock().now().to_msg()
        self.publish_imu(data, stamp)
        self.publish_odometry_and_joints(data, stamp)

    def publish_imu(self, data, stamp) -> None:
        roll = data.angle[0] * self.angle_scale
        pitch = data.angle[1] * self.angle_scale
        yaw = data.angle[2] * self.angle_scale
        qx, qy, qz, qw = quaternion_from_rpy(roll, pitch, yaw)

        message = Imu()
        message.header.stamp = stamp
        message.header.frame_id = self.imu_frame
        message.orientation.x = qx
        message.orientation.y = qy
        message.orientation.z = qz
        message.orientation.w = qw
        message.angular_velocity.x = data.gyro[0] * self.gyro_scale
        message.angular_velocity.y = data.gyro[1] * self.gyro_scale
        message.angular_velocity.z = data.gyro[2] * self.gyro_scale
        message.linear_acceleration.x = (
            data.accel[0] * self.acceleration_scale
        )
        message.linear_acceleration.y = (
            data.accel[1] * self.acceleration_scale
        )
        message.linear_acceleration.z = (
            data.accel[2] * self.acceleration_scale
        )
        message.orientation_covariance = [
            0.02, 0.0, 0.0,
            0.0, 0.02, 0.0,
            0.0, 0.0, 0.05,
        ]
        message.angular_velocity_covariance = [
            0.02, 0.0, 0.0,
            0.0, 0.02, 0.0,
            0.0, 0.0, 0.02,
        ]
        message.linear_acceleration_covariance = [
            0.10, 0.0, 0.0,
            0.0, 0.10, 0.0,
            0.0, 0.0, 0.10,
        ]
        self.imu_publisher.publish(message)

    def publish_odometry_and_joints(self, data, stamp) -> None:
        left_speed = data.left_speed * self.left_feedback_sign
        right_speed = data.right_speed * self.right_feedback_sign
        left_distance = (
            data.left_distance * self.left_feedback_sign
        )
        right_distance = (
            data.right_distance * self.right_feedback_sign
        )

        if self.previous_left_distance is None:
            left_delta = 0.0
            right_delta = 0.0
        else:
            left_delta = (
                left_distance - self.previous_left_distance
            )
            right_delta = (
                right_distance - self.previous_right_distance
            )

            if (
                abs(left_delta) > self.distance_jump_threshold
                or abs(right_delta) > self.distance_jump_threshold
            ):
                self.get_logger().warning(
                    '检测到累计里程跳变，本帧不进行位姿积分'
                )
                left_delta = 0.0
                right_delta = 0.0

        self.previous_left_distance = left_distance
        self.previous_right_distance = right_distance

        self.x, self.y, self.yaw = integrate_differential_drive(
            x=self.x,
            y=self.y,
            yaw=self.yaw,
            left_delta=left_delta,
            right_delta=right_delta,
            wheel_separation=self.wheel_separation,
        )

        linear_speed = (right_speed + left_speed) / 2.0
        angular_speed = (
            right_speed - left_speed
        ) / self.wheel_separation
        qx, qy, qz, qw = quaternion_from_rpy(
            0.0,
            0.0,
            self.yaw,
        )

        odom = Odometry()
        odom.header.stamp = stamp
        odom.header.frame_id = self.odom_frame
        odom.child_frame_id = self.base_frame
        odom.pose.pose.position.x = self.x
        odom.pose.pose.position.y = self.y
        odom.pose.pose.orientation.x = qx
        odom.pose.pose.orientation.y = qy
        odom.pose.pose.orientation.z = qz
        odom.pose.pose.orientation.w = qw
        odom.twist.twist.linear.x = linear_speed
        odom.twist.twist.angular.z = angular_speed
        odom.pose.covariance = [
            0.02, 0.0, 0.0, 0.0, 0.0, 0.0,
            0.0, 0.02, 0.0, 0.0, 0.0, 0.0,
            0.0, 0.0, 99999.0, 0.0, 0.0, 0.0,
            0.0, 0.0, 0.0, 99999.0, 0.0, 0.0,
            0.0, 0.0, 0.0, 0.0, 99999.0, 0.0,
            0.0, 0.0, 0.0, 0.0, 0.0, 0.05,
        ]
        odom.twist.covariance = odom.pose.covariance
        self.odom_publisher.publish(odom)

        transform = TransformStamped()
        transform.header.stamp = stamp
        transform.header.frame_id = self.odom_frame
        transform.child_frame_id = self.base_frame
        transform.transform.translation.x = self.x
        transform.transform.translation.y = self.y
        transform.transform.translation.z = 0.0
        transform.transform.rotation.x = qx
        transform.transform.rotation.y = qy
        transform.transform.rotation.z = qz
        transform.transform.rotation.w = qw
        if self.publish_odom_tf:
            self.tf_broadcaster.sendTransform(transform)

        joints = JointState()
        joints.header.stamp = stamp
        joints.name = ['left_wheel_joint', 'right_wheel_joint']
        # URDF 轮轴为 +Y，车辆向前时显示角度取负。
        joints.position = [
            -left_distance / self.wheel_radius,
            -right_distance / self.wheel_radius,
        ]
        joints.velocity = [
            -left_speed / self.wheel_radius,
            -right_speed / self.wheel_radius,
        ]
        self.joint_publisher.publish(joints)

    def destroy_node(self) -> bool:
        if self.serial_port is not None:
            try:
                self.serial_port.write(stop_command().encode('ascii'))
                self.serial_port.flush()
                self.serial_port.close()
            except (serial.SerialException, OSError):
                pass
            self.serial_port = None
        return super().destroy_node()


def main(args=None) -> None:
    rclpy.init(args=args)
    node = SerialDriver()
    try:
        rclpy.spin(node)
    except KeyboardInterrupt:
        pass
    finally:
        node.destroy_node()
        if rclpy.ok():
            rclpy.shutdown()


if __name__ == '__main__':
    main()
```

### 12.10 参数文件

路径：`car_base_driver/config/base_driver.yaml`

```yaml
car_base_driver:
  ros__parameters:
    port: /dev/ttyS3
    baudrate: 921600
    send_rate: 20.0
    reconnect_interval: 2.0
    cmd_vel_timeout: 0.5

    wheel_separation: 0.150
    wheel_radius: 0.024
    max_wheel_speed: 0.8
    distance_jump_threshold: 0.20

    # 若某侧电机或编码器方向相反，只把对应值改为 -1.0。
    left_command_sign: 1.0
    right_command_sign: 1.0
    left_feedback_sign: 1.0
    right_feedback_sign: 1.0

    # 当前 STM32 输出的线加速度按 g、角速度和姿态角按 degree 处理。
    acceleration_scale: 9.80665
    gyro_scale: 0.017453292519943295
    angle_scale: 0.017453292519943295

    odom_frame: odom
    base_frame: base_footprint
    imu_frame: base_link
    odom_topic: /wheel/odom
    publish_odom_tf: false
```

如果 STM32 已经输出 m/s² 和 rad/s，应将 `acceleration_scale`、`gyro_scale` 改为 `1.0`。必须根据真实 IMU 协议确认单位。

### 12.11 启动文件

路径：`car_base_driver/launch/base_driver.launch.py`

```python
#!/usr/bin/env python3
from launch import LaunchDescription
from launch.actions import DeclareLaunchArgument
from launch.substitutions import LaunchConfiguration
from launch_ros.actions import Node
from launch_ros.substitutions import FindPackageShare
from launch.substitutions import PathJoinSubstitution


def generate_launch_description():
    default_params = PathJoinSubstitution([
        FindPackageShare('car_base_driver'),
        'config',
        'base_driver.yaml',
    ])

    params_arg = DeclareLaunchArgument(
        'params_file',
        default_value=default_params,
    )

    port_arg = DeclareLaunchArgument(
        'port',
        default_value='/dev/ttyS3',
    )

    driver = Node(
        package='car_base_driver',
        executable='serial_driver',
        name='car_base_driver',
        output='screen',
        parameters=[
            LaunchConfiguration('params_file'),
            {'port': LaunchConfiguration('port')},
        ],
    )

    return LaunchDescription([
        params_arg,
        port_arg,
        driver,
    ])
```

### 12.12 编译、测试与单独运行

```bash
cd ~/Robot_Car
source /opt/ros/humble/setup.bash
colcon build --symlink-install --packages-select car_base_driver
source install/setup.bash
colcon test --packages-select car_base_driver
colcon test-result --verbose
```

确认设备：

```bash
ls -l /dev/ttyS3
groups
```

启动底盘：

```bash
ros2 launch car_base_driver base_driver.launch.py
```

另开终端检查：

```bash
source ~/Robot_Car/install/setup.bash
ros2 topic echo /wheel/odom
```

```bash
ros2 topic echo /imu/data
```

低速测试前应架空车轮或将车放到宽阔区域：

```bash
ros2 topic pub --once /cmd_vel geometry_msgs/msg/Twist \
  "{linear: {x: 0.05}, angular: {z: 0.0}}"
```

若车体前进但 `/odom` 的 X 减小，修改对应的 `feedback_sign`；若指令方向错误，修改对应的 `command_sign`。不要通过交换里程计公式掩盖接线方向错误。

---

## 13. 功能包三：car_lidar_driver

### 13.1 功能

该包在树莓派上独立运行，只负责把当前雷达的数据统一为导航系统需要的标准接口：

```text
Topic: /scan
Type: sensor_msgs/msg/LaserScan
Frame: laser_frame
```

当前使用思岚 C1 时，该包调用官方 `sllidar_ros2`。以后更换厂家时，可以：

- 新增一个 launch 文件调用新厂家的 ROS 2 驱动。
- 使用 `scan_adapter` 将厂家 LaserScan 话题和坐标系统一为 `/scan` 与 `laser_frame`。
- 厂家没有 ROS 驱动时，在本包中新建串口或网络解析节点并发布标准 `LaserScan`。

### 13.2 安装思岚 C1 底层驱动

树莓派执行：

```bash
cd ~/Robot_Car/src
git clone -b ros2 https://github.com/Slamtec/sllidar_ros2.git
```

如果已经存在 `sllidar_ros2`，不要重复克隆。连接雷达后确认设备：

```bash
ls -l /dev/ttyUSB*
```

本教程默认 C1 使用 `/dev/ttyUSB0` 和 460800 baud，实际参数以官方说明和设备为准。

### 13.3 创建命令

```bash
cd ~/Robot_Car/src
ros2 pkg create car_lidar_driver \
  --build-type ament_python \
  --dependencies rclpy sensor_msgs
```

### 13.4 完整文件结构

```text
car_lidar_driver/
├── package.xml
├── setup.py
├── setup.cfg
├── resource/
│   └── car_lidar_driver
├── config/
│   └── c1.yaml
├── launch/
│   ├── c1.launch.py
│   └── scan_adapter.launch.py
├── car_lidar_driver/
│   ├── __init__.py
│   ├── adapter_utils.py
│   └── scan_adapter.py
└── test/
    └── test_adapter_utils.py
```

`resource/car_lidar_driver` 和 `car_lidar_driver/__init__.py` 是空文件。

### 13.5 package.xml

路径：`car_lidar_driver/package.xml`

```xml
<?xml version="1.0" encoding="UTF-8"?>
<?xml-model href="http://download.ros.org/schema/package_format3.xsd"
             schematypens="http://www.w3.org/2001/XMLSchema"?>
<package format="3">
  <name>car_lidar_driver</name>
  <version>0.0.1</version>
  <description>导航小车独立雷达驱动与 LaserScan 适配包</description>
  <maintainer email="user@example.com">user</maintainer>
  <license>Apache-2.0</license>

  <buildtool_depend>ament_python</buildtool_depend>

  <depend>rclpy</depend>
  <depend>sensor_msgs</depend>
  <exec_depend>launch</exec_depend>
  <exec_depend>launch_ros</exec_depend>
  <exec_depend>sllidar_ros2</exec_depend>

  <test_depend>python3-pytest</test_depend>
  <test_depend>ament_pytest</test_depend>

  <export>
    <build_type>ament_python</build_type>
  </export>
</package>
```

### 13.6 setup.py

路径：`car_lidar_driver/setup.py`

```python
from glob import glob
import os
from setuptools import find_packages, setup


package_name = 'car_lidar_driver'


setup(
    name=package_name,
    version='0.0.1',
    packages=find_packages(exclude=['test']),
    data_files=[
        (
            'share/ament_index/resource_index/packages',
            ['resource/' + package_name],
        ),
        ('share/' + package_name, ['package.xml']),
        (
            os.path.join('share', package_name, 'launch'),
            glob('launch/*.launch.py'),
        ),
        (
            os.path.join('share', package_name, 'config'),
            glob('config/*.yaml'),
        ),
    ],
    install_requires=['setuptools'],
    zip_safe=True,
    maintainer='user',
    maintainer_email='user@example.com',
    description='导航小车独立雷达驱动与 LaserScan 适配包',
    license='Apache-2.0',
    tests_require=['pytest'],
    entry_points={
        'console_scripts': [
            'scan_adapter = car_lidar_driver.scan_adapter:main',
        ],
    },
)
```

### 13.7 setup.cfg

路径：`car_lidar_driver/setup.cfg`

```ini
[develop]
script_dir=$base/lib/car_lidar_driver

[install]
install_scripts=$base/lib/car_lidar_driver
```

### 13.8 先创建适配工具测试

路径：`car_lidar_driver/test/test_adapter_utils.py`

```python
import pytest

from car_lidar_driver.adapter_utils import (
    resolve_frame_id,
    validate_topic_names,
)


def test_configured_frame_replaces_vendor_frame():
    assert resolve_frame_id('vendor_laser', 'laser_frame') == 'laser_frame'


def test_empty_configured_frame_keeps_vendor_frame():
    assert resolve_frame_id('vendor_laser', '') == 'vendor_laser'


def test_input_and_output_topics_must_be_different():
    with pytest.raises(ValueError):
        validate_topic_names('/scan', '/scan')
```

### 13.9 适配工具

路径：`car_lidar_driver/car_lidar_driver/adapter_utils.py`

```python
def resolve_frame_id(source_frame: str, configured_frame: str) -> str:
    frame = configured_frame.strip()
    return frame if frame else source_frame


def validate_topic_names(input_topic: str, output_topic: str) -> None:
    if not input_topic.strip() or not output_topic.strip():
        raise ValueError('input_topic and output_topic cannot be empty')
    if input_topic == output_topic:
        raise ValueError(
            'input_topic and output_topic must be different '
            'to avoid a publish loop'
        )
```

### 13.10 LaserScan 适配节点

路径：`car_lidar_driver/car_lidar_driver/scan_adapter.py`

该节点用于“厂家驱动已经发布 `LaserScan`，但话题名或 frame 不统一”的情况。思岚 C1 可以直接输出正确接口，因此不需要启动该节点。

```python
#!/usr/bin/env python3
from sensor_msgs.msg import LaserScan
import rclpy
from rclpy.node import Node
from rclpy.qos import qos_profile_sensor_data

from car_lidar_driver.adapter_utils import (
    resolve_frame_id,
    validate_topic_names,
)


class ScanAdapter(Node):
    def __init__(self) -> None:
        super().__init__('scan_adapter')

        self.declare_parameter('input_topic', '/vendor_scan')
        self.declare_parameter('output_topic', '/scan')
        self.declare_parameter('output_frame', 'laser_frame')

        input_topic = str(self.get_parameter('input_topic').value)
        output_topic = str(self.get_parameter('output_topic').value)
        self.output_frame = str(
            self.get_parameter('output_frame').value
        )
        validate_topic_names(input_topic, output_topic)

        self.publisher = self.create_publisher(
            LaserScan,
            output_topic,
            qos_profile_sensor_data,
        )
        self.subscription = self.create_subscription(
            LaserScan,
            input_topic,
            self.scan_callback,
            qos_profile_sensor_data,
        )
        self.get_logger().info(
            f'LaserScan 适配：{input_topic} -> {output_topic}, '
            f'frame={self.output_frame or "保持厂家 frame"}'
        )

    def scan_callback(self, source: LaserScan) -> None:
        output = LaserScan()
        output.header.stamp = source.header.stamp
        output.header.frame_id = resolve_frame_id(
            source.header.frame_id,
            self.output_frame,
        )
        output.angle_min = source.angle_min
        output.angle_max = source.angle_max
        output.angle_increment = source.angle_increment
        output.time_increment = source.time_increment
        output.scan_time = source.scan_time
        output.range_min = source.range_min
        output.range_max = source.range_max
        output.ranges = list(source.ranges)
        output.intensities = list(source.intensities)
        self.publisher.publish(output)


def main(args=None) -> None:
    rclpy.init(args=args)
    node = ScanAdapter()
    try:
        rclpy.spin(node)
    except KeyboardInterrupt:
        pass
    finally:
        node.destroy_node()
        if rclpy.ok():
            rclpy.shutdown()


if __name__ == '__main__':
    main()
```

只修改 `header.frame_id` 并不能代替真实 TF。厂家雷达的实际安装位置仍必须通过 URDF 中 `base_link → laser_frame` 的固定关节正确描述。

### 13.11 思岚 C1 参数

路径：`car_lidar_driver/config/c1.yaml`

```yaml
sllidar_node:
  ros__parameters:
    channel_type: serial
    serial_port: /dev/ttyUSB0
    serial_baudrate: 460800
    frame_id: laser_frame
    inverted: false
    angle_compensate: true
    scan_mode: Standard
```

### 13.12 思岚 C1 启动文件

路径：`car_lidar_driver/launch/c1.launch.py`

```python
#!/usr/bin/env python3
from launch import LaunchDescription
from launch.actions import DeclareLaunchArgument
from launch.substitutions import LaunchConfiguration, PathJoinSubstitution
from launch_ros.actions import Node
from launch_ros.substitutions import FindPackageShare


def generate_launch_description():
    params_file = LaunchConfiguration('params_file')
    serial_port = LaunchConfiguration('serial_port')

    lidar = Node(
        package='sllidar_ros2',
        executable='sllidar_node',
        name='sllidar_node',
        output='screen',
        parameters=[
            params_file,
            {'serial_port': serial_port},
        ],
    )

    return LaunchDescription([
        DeclareLaunchArgument(
            'params_file',
            default_value=PathJoinSubstitution([
                FindPackageShare('car_lidar_driver'),
                'config',
                'c1.yaml',
            ]),
        ),
        DeclareLaunchArgument(
            'serial_port',
            default_value='/dev/ttyUSB0',
        ),
        lidar,
    ])
```

### 13.13 通用适配启动文件

路径：`car_lidar_driver/launch/scan_adapter.launch.py`

```python
#!/usr/bin/env python3
from launch import LaunchDescription
from launch.actions import DeclareLaunchArgument
from launch.substitutions import LaunchConfiguration
from launch_ros.actions import Node


def generate_launch_description():
    return LaunchDescription([
        DeclareLaunchArgument(
            'input_topic',
            default_value='/vendor_scan',
        ),
        DeclareLaunchArgument(
            'output_topic',
            default_value='/scan',
        ),
        DeclareLaunchArgument(
            'output_frame',
            default_value='laser_frame',
        ),
        Node(
            package='car_lidar_driver',
            executable='scan_adapter',
            name='scan_adapter',
            output='screen',
            parameters=[{
                'input_topic': LaunchConfiguration('input_topic'),
                'output_topic': LaunchConfiguration('output_topic'),
                'output_frame': LaunchConfiguration('output_frame'),
            }],
        ),
    ])
```

例如某厂家发布 `/vendor/scan`：

```bash
ros2 launch car_lidar_driver scan_adapter.launch.py \
  input_topic:=/vendor/scan \
  output_topic:=/scan \
  output_frame:=laser_frame
```

### 13.14 编译、测试与独立运行

```bash
cd ~/Robot_Car
source /opt/ros/humble/setup.bash
colcon build --symlink-install \
  --packages-select sllidar_ros2 car_lidar_driver
source install/setup.bash
colcon test --packages-select car_lidar_driver
colcon test-result --verbose
```

独立启动 C1：

```bash
ros2 launch car_lidar_driver c1.launch.py \
  serial_port:=/dev/ttyUSB0
```

另开终端验证统一接口：

```bash
ros2 topic info /scan
ros2 topic hz /scan
ros2 topic echo /scan --once
```

输出应满足：

```text
Type: sensor_msgs/msg/LaserScan
header.frame_id: laser_frame
```

检查模型中的雷达 TF：

```bash
ros2 run tf2_ros tf2_echo base_link laser_frame
```

### 13.15 更换其他厂家雷达

如果新厂家已有 ROS 2 驱动：

1. 在 `car_lidar_driver/launch/` 新增厂家 launch。
2. 启动厂家节点。
3. 优先通过厂家参数或 ROS remap 将话题改为 `/scan`。
4. 无法修改消息 `frame_id` 时，再启动本包的 `scan_adapter`。
5. 测量安装位置并修改 URDF/Xacro 的 `laser_joint`。

如果厂家只提供原始串口或网络协议，应在 `car_lidar_driver/car_lidar_driver/` 新增解析节点。该节点必须按照厂家协议验证帧头、长度和校验码，然后填写 `LaserScan` 的角度、时间、有效距离范围、距离数组及时间戳。不同厂家数据帧格式不同，不能直接复用 C1 的二进制解析逻辑。

---

## 14. 功能包四：car_navigation

### 14.1 功能

该包集中管理：

- 机器人模型与底盘驱动的联合启动。
- 使用 `robot_localization` 融合轮速里程计和 IMU。
- SLAM Toolbox 建图。
- Nav2 定位、规划、避障和控制。
- 虚拟机 RViz 配置。

该包不启动雷达，也不依赖任何厂家雷达驱动。运行本包之前，必须先单独启动 `car_lidar_driver`，并确认标准 `/scan` 已存在。

建图与导航必须分开启动：

- 建图：`slam_toolbox` 发布 `map → odom`。
- 已有地图导航：AMCL 发布 `map → odom`。

### 14.2 创建命令

```bash
cd ~/Robot_Car/src
ros2 pkg create car_navigation --build-type ament_cmake
```

### 14.3 完整文件结构

```text
car_navigation/
├── CMakeLists.txt
├── package.xml
├── config/
│   ├── ekf.yaml
│   ├── navigation.rviz
│   ├── nav2_params.yaml
│   └── slam_toolbox.yaml
└── launch/
    ├── mapping.launch.py
    ├── navigation.launch.py
    ├── robot_bringup.launch.py
    └── rviz.launch.py
```

### 14.4 package.xml

路径：`car_navigation/package.xml`

```xml
<?xml version="1.0" encoding="UTF-8"?>
<?xml-model href="http://download.ros.org/schema/package_format3.xsd"
             schematypens="http://www.w3.org/2001/XMLSchema"?>
<package format="3">
  <name>car_navigation</name>
  <version>0.0.1</version>
  <description>导航小车建图、定位与 Nav2 启动配置</description>
  <maintainer email="user@example.com">user</maintainer>
  <license>Apache-2.0</license>

  <buildtool_depend>ament_cmake</buildtool_depend>

  <exec_depend>launch</exec_depend>
  <exec_depend>launch_ros</exec_depend>
  <exec_depend>car_model_urdf</exec_depend>
  <exec_depend>car_base_driver</exec_depend>
  <exec_depend>robot_state_publisher</exec_depend>
  <exec_depend>robot_localization</exec_depend>
  <exec_depend>slam_toolbox</exec_depend>
  <exec_depend>nav2_bringup</exec_depend>
  <exec_depend>rviz2</exec_depend>

  <test_depend>ament_lint_auto</test_depend>
  <test_depend>ament_lint_common</test_depend>

  <export>
    <build_type>ament_cmake</build_type>
  </export>
</package>
```

### 14.5 CMakeLists.txt

路径：`car_navigation/CMakeLists.txt`

```cmake
cmake_minimum_required(VERSION 3.8)
project(car_navigation)

find_package(ament_cmake REQUIRED)

install(
  DIRECTORY config launch
  DESTINATION share/${PROJECT_NAME}
)

if(BUILD_TESTING)
  find_package(ament_lint_auto REQUIRED)
  ament_lint_auto_find_test_dependencies()
endif()

ament_package()
```

### 14.6 EKF 融合参数

路径：`car_navigation/config/ekf.yaml`

底盘驱动只提供原始轮速里程计和 IMU。EKF 使用轮速的前进速度、轮速角速度、IMU 航向角和 IMU Z 轴角速度，输出最终 `/odom`。`imu0_relative: true` 会以启动时姿态为零点，避免 IMU 上电航向与 `odom` 初始方向不一致。

```yaml
ekf_filter_node:
  ros__parameters:
    use_sim_time: false
    frequency: 30.0
    sensor_timeout: 0.2
    two_d_mode: true
    transform_time_offset: 0.0
    transform_timeout: 0.1
    print_diagnostics: true
    debug: false
    publish_tf: true
    publish_acceleration: false

    map_frame: map
    odom_frame: odom
    base_link_frame: base_footprint
    world_frame: odom

    odom0: /wheel/odom
    odom0_config: [false, false, false,
                   false, false, false,
                   true,  false, false,
                   false, false, true,
                   false, false, false]
    odom0_queue_size: 10
    odom0_differential: false
    odom0_relative: false

    imu0: /imu/data
    imu0_config: [false, false, false,
                  false, false, true,
                  false, false, false,
                  false, false, true,
                  false, false, false]
    imu0_queue_size: 10
    imu0_differential: false
    imu0_relative: true
    imu0_remove_gravitational_acceleration: true
```

若 IMU 航向角在室内受到磁场干扰并发生跳变，将 `imu0_config` 中代表 yaw 的第 6 个值改为 `false`，只融合 IMU 的 Z 轴角速度。无论使用哪种配置，车辆静止时 `angular_velocity.z` 都应接近零，从上方看逆时针转动车辆时应为正。

### 14.7 SLAM Toolbox 参数

路径：`car_navigation/config/slam_toolbox.yaml`

```yaml
slam_toolbox:
  ros__parameters:
    use_sim_time: false

    solver_plugin: solver_plugins::CeresSolver
    ceres_linear_solver: SPARSE_NORMAL_CHOLESKY
    ceres_preconditioner: SCHUR_JACOBI
    ceres_trust_strategy: LEVENBERG_MARQUARDT
    ceres_dogleg_type: TRADITIONAL_DOGLEG
    ceres_loss_function: None

    odom_frame: odom
    map_frame: map
    base_frame: base_footprint
    scan_topic: /scan
    mode: mapping

    debug_logging: false
    throttle_scans: 1
    transform_publish_period: 0.02
    map_update_interval: 2.0
    resolution: 0.05
    max_laser_range: 12.0
    minimum_time_interval: 0.20
    transform_timeout: 0.20
    tf_buffer_duration: 30.0
    stack_size_to_use: 40000000
    enable_interactive_mode: true

    use_scan_matching: true
    use_scan_barycenter: true
    minimum_travel_distance: 0.05
    minimum_travel_heading: 0.05
    scan_buffer_size: 10
    scan_buffer_maximum_scan_distance: 10.0
    link_match_minimum_response_fine: 0.10
    link_scan_maximum_distance: 1.5
    loop_search_maximum_distance: 3.0
    do_loop_closing: true
    loop_match_minimum_chain_size: 10
    loop_match_maximum_variance_coarse: 3.0
    loop_match_minimum_response_coarse: 0.35
    loop_match_minimum_response_fine: 0.45

    correlation_search_space_dimension: 0.5
    correlation_search_space_resolution: 0.01
    correlation_search_space_smear_deviation: 0.10
    loop_search_space_dimension: 8.0
    loop_search_space_resolution: 0.05
    loop_search_space_smear_deviation: 0.03
    distance_variance_penalty: 0.5
    angle_variance_penalty: 1.0
    fine_search_angle_offset: 0.00349
    coarse_search_angle_offset: 0.349
    coarse_angle_resolution: 0.0349
    minimum_angle_penalty: 0.9
    minimum_distance_penalty: 0.5
    use_response_expansion: true
```

### 14.8 Nav2 参数

路径：`car_navigation/config/nav2_params.yaml`

```yaml
amcl:
  ros__parameters:
    use_sim_time: false
    alpha1: 0.2
    alpha2: 0.2
    alpha3: 0.2
    alpha4: 0.2
    alpha5: 0.2
    base_frame_id: base_footprint
    beam_skip_distance: 0.5
    beam_skip_error_threshold: 0.9
    beam_skip_threshold: 0.3
    do_beamskip: false
    global_frame_id: map
    lambda_short: 0.1
    laser_likelihood_max_dist: 2.0
    laser_max_range: 12.0
    laser_min_range: -1.0
    laser_model_type: likelihood_field
    max_beams: 60
    max_particles: 2000
    min_particles: 500
    odom_frame_id: odom
    pf_err: 0.05
    pf_z: 0.99
    recovery_alpha_fast: 0.0
    recovery_alpha_slow: 0.0
    resample_interval: 1
    robot_model_type: nav2_amcl::DifferentialMotionModel
    save_pose_rate: 0.5
    sigma_hit: 0.2
    tf_broadcast: true
    transform_tolerance: 1.0
    update_min_a: 0.10
    update_min_d: 0.05
    z_hit: 0.5
    z_max: 0.05
    z_rand: 0.5
    z_short: 0.05
    scan_topic: scan

amcl_map_client:
  ros__parameters:
    use_sim_time: false

amcl_rclcpp_node:
  ros__parameters:
    use_sim_time: false

bt_navigator:
  ros__parameters:
    use_sim_time: false
    global_frame: map
    robot_base_frame: base_footprint
    odom_topic: /odom
    bt_loop_duration: 10
    default_server_timeout: 20
    enable_groot_monitoring: false
    groot_zmq_publisher_port: 1666
    groot_zmq_server_port: 1667

bt_navigator_rclcpp_node:
  ros__parameters:
    use_sim_time: false

controller_server:
  ros__parameters:
    use_sim_time: false
    controller_frequency: 20.0
    min_x_velocity_threshold: 0.001
    min_y_velocity_threshold: 0.5
    min_theta_velocity_threshold: 0.001
    failure_tolerance: 0.3
    progress_checker_plugin: progress_checker
    goal_checker_plugins: [general_goal_checker]
    controller_plugins: [FollowPath]

    progress_checker:
      plugin: nav2_controller::SimpleProgressChecker
      required_movement_radius: 0.10
      movement_time_allowance: 10.0

    general_goal_checker:
      stateful: true
      plugin: nav2_controller::SimpleGoalChecker
      xy_goal_tolerance: 0.15
      yaw_goal_tolerance: 0.15

    FollowPath:
      plugin: dwb_core::DWBLocalPlanner
      debug_trajectory_details: false
      min_vel_x: -0.15
      min_vel_y: 0.0
      max_vel_x: 0.30
      max_vel_y: 0.0
      max_vel_theta: 1.20
      min_speed_xy: 0.0
      max_speed_xy: 0.30
      min_speed_theta: 0.0
      acc_lim_x: 0.50
      acc_lim_y: 0.0
      acc_lim_theta: 1.50
      decel_lim_x: -0.50
      decel_lim_y: 0.0
      decel_lim_theta: -1.50
      vx_samples: 20
      vy_samples: 1
      vtheta_samples: 40
      sim_time: 1.7
      linear_granularity: 0.05
      angular_granularity: 0.025
      transform_tolerance: 0.2
      xy_goal_tolerance: 0.15
      trans_stopped_velocity: 0.05
      short_circuit_trajectory_evaluation: true
      stateful: true
      critics:
        - RotateToGoal
        - Oscillation
        - BaseObstacle
        - GoalAlign
        - PathAlign
        - PathDist
        - GoalDist
      BaseObstacle.scale: 0.02
      PathAlign.scale: 32.0
      PathAlign.forward_point_distance: 0.10
      GoalAlign.scale: 24.0
      GoalAlign.forward_point_distance: 0.10
      PathDist.scale: 32.0
      GoalDist.scale: 24.0
      RotateToGoal.scale: 32.0
      RotateToGoal.slowing_factor: 5.0
      RotateToGoal.lookahead_time: -1.0

controller_server_rclcpp_node:
  ros__parameters:
    use_sim_time: false

local_costmap:
  local_costmap:
    ros__parameters:
      update_frequency: 5.0
      publish_frequency: 2.0
      global_frame: odom
      robot_base_frame: base_footprint
      use_sim_time: false
      rolling_window: true
      width: 3
      height: 3
      resolution: 0.05
      footprint: "[[0.11, 0.09], [0.11, -0.09], [-0.105, -0.09], [-0.105, 0.09]]"
      footprint_padding: 0.01
      plugins: [voxel_layer, inflation_layer]
      voxel_layer:
        plugin: nav2_costmap_2d::VoxelLayer
        enabled: true
        publish_voxel_map: true
        origin_z: 0.0
        z_resolution: 0.05
        z_voxels: 16
        max_obstacle_height: 2.0
        mark_threshold: 0
        observation_sources: scan
        scan:
          topic: /scan
          max_obstacle_height: 2.0
          clearing: true
          marking: true
          data_type: LaserScan
          raytrace_max_range: 12.0
          raytrace_min_range: 0.05
          obstacle_max_range: 10.0
          obstacle_min_range: 0.05
      inflation_layer:
        plugin: nav2_costmap_2d::InflationLayer
        cost_scaling_factor: 3.0
        inflation_radius: 0.30
      always_send_full_costmap: true
  local_costmap_client:
    ros__parameters:
      use_sim_time: false
  local_costmap_rclcpp_node:
    ros__parameters:
      use_sim_time: false

global_costmap:
  global_costmap:
    ros__parameters:
      update_frequency: 1.0
      publish_frequency: 1.0
      global_frame: map
      robot_base_frame: base_footprint
      use_sim_time: false
      resolution: 0.05
      track_unknown_space: true
      footprint: "[[0.11, 0.09], [0.11, -0.09], [-0.105, -0.09], [-0.105, 0.09]]"
      footprint_padding: 0.01
      plugins: [static_layer, obstacle_layer, inflation_layer]
      static_layer:
        plugin: nav2_costmap_2d::StaticLayer
        map_subscribe_transient_local: true
      obstacle_layer:
        plugin: nav2_costmap_2d::ObstacleLayer
        enabled: true
        observation_sources: scan
        scan:
          topic: /scan
          max_obstacle_height: 2.0
          clearing: true
          marking: true
          data_type: LaserScan
          raytrace_max_range: 12.0
          raytrace_min_range: 0.05
          obstacle_max_range: 10.0
          obstacle_min_range: 0.05
      inflation_layer:
        plugin: nav2_costmap_2d::InflationLayer
        cost_scaling_factor: 3.0
        inflation_radius: 0.30
      always_send_full_costmap: true
  global_costmap_client:
    ros__parameters:
      use_sim_time: false
  global_costmap_rclcpp_node:
    ros__parameters:
      use_sim_time: false

map_server:
  ros__parameters:
    use_sim_time: false
    yaml_filename: ""

map_saver:
  ros__parameters:
    use_sim_time: false
    save_map_timeout: 5.0
    free_thresh_default: 0.25
    occupied_thresh_default: 0.65
    map_subscribe_transient_local: true

planner_server:
  ros__parameters:
    expected_planner_frequency: 5.0
    use_sim_time: false
    planner_plugins: [GridBased]
    GridBased:
      plugin: nav2_navfn_planner/NavfnPlanner
      tolerance: 0.5
      use_astar: false
      allow_unknown: true

planner_server_rclcpp_node:
  ros__parameters:
    use_sim_time: false

smoother_server:
  ros__parameters:
    use_sim_time: false
    smoother_plugins: [simple_smoother]
    simple_smoother:
      plugin: nav2_smoother::SimpleSmoother
      tolerance: 1.0e-10
      max_its: 1000
      do_refinement: true

behavior_server:
  ros__parameters:
    costmap_topic: local_costmap/costmap_raw
    footprint_topic: local_costmap/published_footprint
    cycle_frequency: 10.0
    behavior_plugins: [spin, backup, drive_on_heading, wait]
    spin:
      plugin: nav2_behaviors/Spin
    backup:
      plugin: nav2_behaviors/BackUp
    drive_on_heading:
      plugin: nav2_behaviors/DriveOnHeading
    wait:
      plugin: nav2_behaviors/Wait
    global_frame: odom
    robot_base_frame: base_footprint
    transform_tolerance: 0.1
    use_sim_time: false
    simulate_ahead_time: 2.0
    max_rotational_vel: 1.0
    min_rotational_vel: 0.2
    rotational_acc_lim: 1.5

robot_state_publisher:
  ros__parameters:
    use_sim_time: false

waypoint_follower:
  ros__parameters:
    loop_rate: 20
    stop_on_failure: false
    waypoint_task_executor_plugin: wait_at_waypoint
    wait_at_waypoint:
      plugin: nav2_waypoint_follower::WaitAtWaypoint
      enabled: true
      waypoint_pause_duration: 0

velocity_smoother:
  ros__parameters:
    use_sim_time: false
    smoothing_frequency: 20.0
    scale_velocities: false
    feedback: OPEN_LOOP
    max_velocity: [0.30, 0.0, 1.20]
    min_velocity: [-0.15, 0.0, -1.20]
    max_accel: [0.50, 0.0, 1.50]
    max_decel: [-0.50, 0.0, -1.50]
    odom_topic: odom
    odom_duration: 0.1
    deadband_velocity: [0.0, 0.0, 0.0]
    velocity_timeout: 1.0
```

以上速度参数是首次低速调试值。实车完成方向、急停和里程计验证前，不要提高速度。

### 14.9 模型、底盘与 EKF 联合启动文件

路径：`car_navigation/launch/robot_bringup.launch.py`

```python
#!/usr/bin/env python3
from launch import LaunchDescription
from launch.actions import DeclareLaunchArgument, IncludeLaunchDescription
from launch.launch_description_sources import PythonLaunchDescriptionSource
from launch.substitutions import LaunchConfiguration, PathJoinSubstitution
from launch_ros.actions import Node
from launch_ros.substitutions import FindPackageShare


def generate_launch_description():
    use_sim_time = LaunchConfiguration('use_sim_time')
    base_port = LaunchConfiguration('base_port')
    ekf_params_file = LaunchConfiguration('ekf_params_file')

    description_launch = IncludeLaunchDescription(
        PythonLaunchDescriptionSource(
            PathJoinSubstitution([
                FindPackageShare('car_model_urdf'),
                'launch',
                'description.launch.py',
            ])
        ),
        launch_arguments={
            'use_sim_time': use_sim_time,
        }.items(),
    )

    base_driver_launch = IncludeLaunchDescription(
        PythonLaunchDescriptionSource(
            PathJoinSubstitution([
                FindPackageShare('car_base_driver'),
                'launch',
                'base_driver.launch.py',
            ])
        ),
        launch_arguments={
            'port': base_port,
        }.items(),
    )

    ekf_node = Node(
        package='robot_localization',
        executable='ekf_node',
        name='ekf_filter_node',
        output='screen',
        parameters=[
            ekf_params_file,
            {'use_sim_time': use_sim_time},
        ],
        remappings=[
            ('odometry/filtered', '/odom'),
        ],
    )

    return LaunchDescription([
        DeclareLaunchArgument(
            'use_sim_time',
            default_value='false',
        ),
        DeclareLaunchArgument(
            'base_port',
            default_value='/dev/ttyS3',
        ),
        DeclareLaunchArgument(
            'ekf_params_file',
            default_value=PathJoinSubstitution([
                FindPackageShare('car_navigation'),
                'config',
                'ekf.yaml',
            ]),
        ),
        description_launch,
        base_driver_launch,
        ekf_node,
    ])
```

该文件启动机器人模型、串口底盘和 EKF。底盘发布 `/wheel/odom` 与 `/imu/data`，EKF 发布 `/odom` 和 `odom → base_footprint`。雷达必须通过 `car_lidar_driver` 在另一个终端独立启动。

### 14.10 建图启动文件

路径：`car_navigation/launch/mapping.launch.py`

```python
#!/usr/bin/env python3
from launch import LaunchDescription
from launch.actions import DeclareLaunchArgument, IncludeLaunchDescription
from launch.launch_description_sources import PythonLaunchDescriptionSource
from launch.substitutions import LaunchConfiguration, PathJoinSubstitution
from launch_ros.substitutions import FindPackageShare


def generate_launch_description():
    use_sim_time = LaunchConfiguration('use_sim_time')
    base_port = LaunchConfiguration('base_port')
    slam_params_file = LaunchConfiguration('slam_params_file')

    robot_bringup = IncludeLaunchDescription(
        PythonLaunchDescriptionSource(
            PathJoinSubstitution([
                FindPackageShare('car_navigation'),
                'launch',
                'robot_bringup.launch.py',
            ])
        ),
        launch_arguments={
            'use_sim_time': use_sim_time,
            'base_port': base_port,
        }.items(),
    )

    slam_toolbox = IncludeLaunchDescription(
        PythonLaunchDescriptionSource(
            PathJoinSubstitution([
                FindPackageShare('slam_toolbox'),
                'launch',
                'online_async_launch.py',
            ])
        ),
        launch_arguments={
            'use_sim_time': use_sim_time,
            'slam_params_file': slam_params_file,
        }.items(),
    )

    return LaunchDescription([
        DeclareLaunchArgument(
            'use_sim_time',
            default_value='false',
        ),
        DeclareLaunchArgument(
            'base_port',
            default_value='/dev/ttyS3',
        ),
        DeclareLaunchArgument(
            'slam_params_file',
            default_value=PathJoinSubstitution([
                FindPackageShare('car_navigation'),
                'config',
                'slam_toolbox.yaml',
            ]),
        ),
        robot_bringup,
        slam_toolbox,
    ])
```

### 14.11 已有地图导航启动文件

路径：`car_navigation/launch/navigation.launch.py`

```python
#!/usr/bin/env python3
import os

from launch import LaunchDescription
from launch.actions import DeclareLaunchArgument, IncludeLaunchDescription
from launch.launch_description_sources import PythonLaunchDescriptionSource
from launch.substitutions import LaunchConfiguration, PathJoinSubstitution
from launch_ros.substitutions import FindPackageShare


def generate_launch_description():
    use_sim_time = LaunchConfiguration('use_sim_time')
    base_port = LaunchConfiguration('base_port')
    map_file = LaunchConfiguration('map')
    params_file = LaunchConfiguration('params_file')

    robot_bringup = IncludeLaunchDescription(
        PythonLaunchDescriptionSource(
            PathJoinSubstitution([
                FindPackageShare('car_navigation'),
                'launch',
                'robot_bringup.launch.py',
            ])
        ),
        launch_arguments={
            'use_sim_time': use_sim_time,
            'base_port': base_port,
        }.items(),
    )

    nav2_bringup = IncludeLaunchDescription(
        PythonLaunchDescriptionSource(
            PathJoinSubstitution([
                FindPackageShare('nav2_bringup'),
                'launch',
                'bringup_launch.py',
            ])
        ),
        launch_arguments={
            'map': map_file,
            'use_sim_time': use_sim_time,
            'params_file': params_file,
            'autostart': 'true',
        }.items(),
    )

    return LaunchDescription([
        DeclareLaunchArgument(
            'use_sim_time',
            default_value='false',
        ),
        DeclareLaunchArgument(
            'base_port',
            default_value='/dev/ttyS3',
        ),
        DeclareLaunchArgument(
            'map',
            default_value=os.path.expanduser('~/maps/my_map.yaml'),
            description='已保存地图的 YAML 文件',
        ),
        DeclareLaunchArgument(
            'params_file',
            default_value=PathJoinSubstitution([
                FindPackageShare('car_navigation'),
                'config',
                'nav2_params.yaml',
            ]),
        ),
        robot_bringup,
        nav2_bringup,
    ])
```

### 14.12 虚拟机 RViz 启动文件

路径：`car_navigation/launch/rviz.launch.py`

```python
#!/usr/bin/env python3
from launch import LaunchDescription
from launch_ros.actions import Node
from launch_ros.substitutions import FindPackageShare
from launch.substitutions import PathJoinSubstitution


def generate_launch_description():
    rviz_config = PathJoinSubstitution([
        FindPackageShare('car_navigation'),
        'config',
        'navigation.rviz',
    ])

    return LaunchDescription([
        Node(
            package='rviz2',
            executable='rviz2',
            arguments=['-d', rviz_config],
            output='screen',
        ),
    ])
```

### 14.13 导航 RViz 配置

路径：`car_navigation/config/navigation.rviz`

```yaml
Panels:
  - Class: rviz_common/Displays
    Name: Displays
  - Class: rviz_common/Views
    Name: Views
  - Class: nav2_rviz_plugins/Navigation 2
    Name: Navigation 2
Visualization Manager:
  Class: ""
  Displays:
    - Alpha: 0.5
      Cell Size: 1
      Class: rviz_default_plugins/Grid
      Color: 160; 160; 164
      Enabled: true
      Name: Grid
      Plane: XY
    - Class: rviz_default_plugins/Map
      Enabled: true
      Name: Map
      Topic:
        Durability Policy: Transient Local
        Reliability Policy: Reliable
        Value: /map
      Update Topic:
        Value: /map_updates
    - Class: rviz_default_plugins/RobotModel
      Description Source: Topic
      Description Topic:
        Durability Policy: Transient Local
        Reliability Policy: Reliable
        Value: /robot_description
      Enabled: true
      Name: RobotModel
      Visual Enabled: true
      Collision Enabled: false
    - Class: rviz_default_plugins/LaserScan
      Enabled: true
      Name: LaserScan
      Size (m): 0.02
      Style: Points
      Topic:
        Reliability Policy: Best Effort
        Value: /scan
    - Class: rviz_default_plugins/TF
      Enabled: true
      Frame Timeout: 15
      Name: TF
      Show Names: false
    - Class: rviz_default_plugins/Path
      Enabled: true
      Name: GlobalPlan
      Topic:
        Reliability Policy: Reliable
        Value: /plan
    - Class: rviz_default_plugins/Path
      Enabled: true
      Name: LocalPlan
      Topic:
        Reliability Policy: Reliable
        Value: /local_plan
  Global Options:
    Background Color: 48; 48; 48
    Fixed Frame: map
    Frame Rate: 30
  Name: root
  Tools:
    - Class: rviz_default_plugins/Interact
    - Class: rviz_default_plugins/MoveCamera
    - Class: rviz_default_plugins/Select
    - Class: rviz_default_plugins/SetInitialPose
      Topic: /initialpose
    - Class: rviz_default_plugins/SetGoal
      Topic: /goal_pose
  Views:
    Current:
      Class: rviz_default_plugins/TopDownOrtho
      Name: Top View
      Scale: 80
      X: 0
      Y: 0
Window Geometry:
  Height: 900
  Width: 1400
```

如果当前 RViz 版本没有自动识别 RobotModel 的 Topic 模式，在界面中将：

```text
RobotModel → Description Source = Topic
RobotModel → Description Topic = /robot_description
```

### 14.14 编译与单独验证

树莓派：

```bash
cd ~/Robot_Car
source /opt/ros/humble/setup.bash
colcon build --symlink-install
source install/setup.bash
```

先在另一个终端启动第 13 章的雷达包，再验证导航所需的标准输入：

```bash
ros2 topic info /scan
ros2 topic hz /scan
ros2 topic echo /scan --once
```

检查 EKF 的两个输入和一个输出：

```bash
ros2 topic hz /wheel/odom
ros2 topic hz /imu/data
ros2 topic hz /odom
```

确认只有 EKF 发布 `odom → base_footprint`：

```bash
ros2 node info /ekf_filter_node
ros2 run tf2_ros tf2_echo odom base_footprint
```

检查完整 TF：

```bash
ros2 run tf2_ros tf2_echo base_link laser_frame
```

```bash
ros2 run tf2_ros tf2_echo odom base_footprint
```

---

## 15. 功能包五：car_control_tools

### 15.1 功能

该包在虚拟机运行。用户在终端输入：

```text
x y
```

并按 Enter 后，节点向 Nav2 的 `navigate_to_pose` Action 发送 `map` 坐标系目标。也可以输入：

```text
x y yaw角度
```

第三个参数单位为度；只输入 x、y 时默认最终朝向为 0°。

### 15.2 创建命令

```bash
cd ~/Robot_Car/src
ros2 pkg create car_control_tools \
  --build-type ament_python \
  --dependencies rclpy geometry_msgs nav2_msgs action_msgs
```

### 15.3 完整文件结构

```text
car_control_tools/
├── package.xml
├── setup.py
├── setup.cfg
├── resource/
│   └── car_control_tools
├── car_control_tools/
│   ├── __init__.py
│   ├── goal_utils.py
│   └── terminal_goal.py
└── test/
    └── test_goal_utils.py
```

`resource/car_control_tools` 与 `car_control_tools/__init__.py` 是空文件。

### 15.4 package.xml

路径：`car_control_tools/package.xml`

```xml
<?xml version="1.0" encoding="UTF-8"?>
<?xml-model href="http://download.ros.org/schema/package_format3.xsd"
             schematypens="http://www.w3.org/2001/XMLSchema"?>
<package format="3">
  <name>car_control_tools</name>
  <version>0.0.1</version>
  <description>从终端向 Nav2 发送地图坐标目标</description>
  <maintainer email="user@example.com">user</maintainer>
  <license>Apache-2.0</license>

  <buildtool_depend>ament_python</buildtool_depend>

  <depend>rclpy</depend>
  <depend>geometry_msgs</depend>
  <depend>nav2_msgs</depend>
  <depend>action_msgs</depend>

  <test_depend>python3-pytest</test_depend>
  <test_depend>ament_pytest</test_depend>

  <export>
    <build_type>ament_python</build_type>
  </export>
</package>
```

### 15.5 setup.py

路径：`car_control_tools/setup.py`

```python
from setuptools import find_packages, setup


package_name = 'car_control_tools'


setup(
    name=package_name,
    version='0.0.1',
    packages=find_packages(exclude=['test']),
    data_files=[
        (
            'share/ament_index/resource_index/packages',
            ['resource/' + package_name],
        ),
        ('share/' + package_name, ['package.xml']),
    ],
    install_requires=['setuptools'],
    zip_safe=True,
    maintainer='user',
    maintainer_email='user@example.com',
    description='从终端向 Nav2 发送地图坐标目标',
    license='Apache-2.0',
    tests_require=['pytest'],
    entry_points={
        'console_scripts': [
            'terminal_goal = car_control_tools.terminal_goal:main',
        ],
    },
)
```

### 15.6 setup.cfg

路径：`car_control_tools/setup.cfg`

```ini
[develop]
script_dir=$base/lib/car_control_tools

[install]
install_scripts=$base/lib/car_control_tools
```

### 15.7 先创建输入解析测试

路径：`car_control_tools/test/test_goal_utils.py`

```python
import math

import pytest

from car_control_tools.goal_utils import parse_goal_text


def test_xy_input_uses_zero_yaw():
    x, y, yaw = parse_goal_text('1.2 -0.5')
    assert x == 1.2
    assert y == -0.5
    assert yaw == 0.0


def test_optional_yaw_is_converted_from_degrees():
    x, y, yaw = parse_goal_text('1.0 2.0 90')
    assert x == 1.0
    assert y == 2.0
    assert math.isclose(yaw, math.pi / 2.0)


def test_invalid_field_count_is_rejected():
    with pytest.raises(ValueError):
        parse_goal_text('1.0')
```

### 15.8 输入解析工具

路径：`car_control_tools/car_control_tools/goal_utils.py`

```python
import math
from typing import Tuple


def parse_goal_text(text: str) -> Tuple[float, float, float]:
    values = text.split()
    if len(values) not in (2, 3):
        raise ValueError('请输入 x y 或 x y yaw角度')

    try:
        x = float(values[0])
        y = float(values[1])
        yaw_degrees = float(values[2]) if len(values) == 3 else 0.0
    except ValueError as error:
        raise ValueError('坐标和角度必须是数字') from error

    return x, y, math.radians(yaw_degrees)


def yaw_to_quaternion(yaw: float) -> Tuple[float, float]:
    return math.sin(yaw / 2.0), math.cos(yaw / 2.0)
```

### 15.9 终端目标节点

路径：`car_control_tools/car_control_tools/terminal_goal.py`

```python
#!/usr/bin/env python3
import time
from typing import Optional

from action_msgs.msg import GoalStatus
from nav2_msgs.action import NavigateToPose
import rclpy
from rclpy.action import ActionClient
from rclpy.action.client import ClientGoalHandle
from rclpy.node import Node

from car_control_tools.goal_utils import (
    parse_goal_text,
    yaw_to_quaternion,
)


class TerminalGoalClient(Node):
    def __init__(self) -> None:
        super().__init__('terminal_goal_client')
        self.action_client = ActionClient(
            self,
            NavigateToPose,
            'navigate_to_pose',
        )
        self.active_goal: Optional[ClientGoalHandle] = None
        self.last_feedback_time = 0.0

    def feedback_callback(self, feedback_message) -> None:
        now = time.monotonic()
        if now - self.last_feedback_time < 1.0:
            return
        self.last_feedback_time = now
        feedback = feedback_message.feedback
        self.get_logger().info(
            f'剩余距离：{feedback.distance_remaining:.2f} m'
        )

    def send_goal(self, x: float, y: float, yaw: float) -> None:
        self.get_logger().info('等待 Nav2 NavigateToPose 服务……')
        if not self.action_client.wait_for_server(timeout_sec=10.0):
            self.get_logger().error(
                '未找到 navigate_to_pose，请确认 Nav2 已启动并处于 active'
            )
            return

        qz, qw = yaw_to_quaternion(yaw)
        goal = NavigateToPose.Goal()
        goal.pose.header.frame_id = 'map'
        goal.pose.header.stamp = self.get_clock().now().to_msg()
        goal.pose.pose.position.x = x
        goal.pose.pose.position.y = y
        goal.pose.pose.position.z = 0.0
        goal.pose.pose.orientation.z = qz
        goal.pose.pose.orientation.w = qw

        self.get_logger().info(
            f'发送目标：x={x:.3f}, y={y:.3f}, '
            f'yaw={yaw:.3f} rad'
        )
        send_future = self.action_client.send_goal_async(
            goal,
            feedback_callback=self.feedback_callback,
        )
        rclpy.spin_until_future_complete(self, send_future)
        goal_handle = send_future.result()

        if goal_handle is None or not goal_handle.accepted:
            self.get_logger().error('目标被 Nav2 拒绝')
            return

        self.active_goal = goal_handle
        self.get_logger().info('目标已接受，小车开始导航')
        result_future = goal_handle.get_result_async()
        rclpy.spin_until_future_complete(self, result_future)
        wrapped_result = result_future.result()
        self.active_goal = None

        if wrapped_result is None:
            self.get_logger().error('未收到导航结果')
            return

        status = wrapped_result.status
        if status == GoalStatus.STATUS_SUCCEEDED:
            self.get_logger().info('导航成功')
        elif status == GoalStatus.STATUS_CANCELED:
            self.get_logger().warning('导航已取消')
        elif status == GoalStatus.STATUS_ABORTED:
            self.get_logger().error('导航失败或被中止')
        else:
            self.get_logger().warning(f'导航结束，状态码：{status}')

    def cancel_active_goal(self) -> None:
        if self.active_goal is None:
            return
        cancel_future = self.active_goal.cancel_goal_async()
        rclpy.spin_until_future_complete(self, cancel_future)
        self.get_logger().warning('已请求取消当前目标')
        self.active_goal = None


def main(args=None) -> None:
    rclpy.init(args=args)
    node = TerminalGoalClient()

    print('输入格式：x y 或 x y yaw角度')
    print('示例：1.5 -0.3')
    print('示例：1.5 -0.3 90')
    print('输入 q 后按 Enter 退出')

    try:
        while rclpy.ok():
            text = input('\n目标坐标> ').strip()
            if text.lower() in ('q', 'quit', 'exit'):
                break
            if not text:
                continue

            try:
                x, y, yaw = parse_goal_text(text)
            except ValueError as error:
                print(f'输入错误：{error}')
                continue

            node.send_goal(x, y, yaw)
    except (KeyboardInterrupt, EOFError):
        print('\n正在退出……')
        node.cancel_active_goal()
    finally:
        node.destroy_node()
        if rclpy.ok():
            rclpy.shutdown()


if __name__ == '__main__':
    main()
```

### 15.10 编译、测试与运行

```bash
cd ~/Robot_Car
source /opt/ros/humble/setup.bash
colcon build --symlink-install --packages-select car_control_tools
source install/setup.bash
colcon test --packages-select car_control_tools
colcon test-result --verbose
```

Nav2 启动并完成初始定位后运行：

```bash
ros2 run car_control_tools terminal_goal
```

输入：

```text
1.0 0.5
```

按 Enter 后，小车将前往地图坐标 `x=1.0 m, y=0.5 m`，最终朝向为 0°。

---

## 16. 树莓派与虚拟机通信配置

### 16.1 网络要求

- 虚拟机网卡使用桥接模式。
- 树莓派与虚拟机位于同一个局域网。
- 两端能够互相 `ping`。
- 两端 ROS 2 Humble 的 `ROS_DOMAIN_ID` 相同。
- 两端使用相同 DDS 实现。
- `ROS_LOCALHOST_ONLY` 必须为 `0`。

假设使用 `ROS_DOMAIN_ID=30`。树莓派和虚拟机都把以下内容追加到 `~/.bashrc`：

```bash
source /opt/ros/humble/setup.bash
source ~/Robot_Car/install/setup.bash
export ROS_DOMAIN_ID=30
export ROS_LOCALHOST_ONLY=0
export RMW_IMPLEMENTATION=rmw_cyclonedds_cpp
```

让当前终端立即生效：

```bash
source ~/.bashrc
```

检查两端配置：

```bash
echo "$ROS_DOMAIN_ID"
echo "$ROS_LOCALHOST_ONLY"
echo "$RMW_IMPLEMENTATION"
```

两端都应分别输出：

```text
30
0
rmw_cyclonedds_cpp
```

### 16.2 通信测试

树莓派：

```bash
ros2 topic pub /network_test std_msgs/msg/String "{data: 'hello'}" -r 1
```

虚拟机：

```bash
ros2 topic echo /network_test
```

虚拟机能持续收到 `hello` 后，再开始测试整车。

如果无法收到：

```bash
ping 树莓派IP
ros2 multicast receive
```

然后在树莓派执行：

```bash
ros2 multicast send
```

若 ping 正常但组播不通，应检查虚拟机桥接网卡、宿主机防火墙、路由器客户端隔离和无线网络组播限制。

---

## 17. 整体编译

### 17.1 树莓派

树莓派的 `~/Robot_Car/src` 中应包含：

```text
car_model_urdf
car_base_driver
car_lidar_driver
car_navigation
car_control_tools
sllidar_ros2
```

执行：

```bash
cd ~/Robot_Car
source /opt/ros/humble/setup.bash
rosdep install --from-paths src --ignore-src -r -y
colcon build --symlink-install
source install/setup.bash
```

### 17.2 虚拟机

虚拟机至少复制以下包：

```text
car_model_urdf
car_navigation
car_control_tools
```

然后执行：

```bash
cd ~/Robot_Car
source /opt/ros/humble/setup.bash
colcon build --symlink-install
source install/setup.bash
```

每次修改源代码后都要重新编译并重新执行：

```bash
source ~/Robot_Car/install/setup.bash
```

---

## 18. 第一次实车安全验证

不要第一次启动就直接建图。依次验证以下项目。

### 18.1 检查串口原始反馈

```bash
python3 ~/Robot_Car/src/car_base_driver/car_base_driver/serial_driver.py
```

正式运行建议使用 `ros2 run` 或 launch；直接运行只用于快速检查 Python 报错。

### 18.2 检查停车保护

启动底盘节点后，不发布 `/cmd_vel`，确认下位机持续收到零速度。发布一次短速度命令后等待超过 0.5 秒，小车必须自动停车。

### 18.3 架空检查方向

发送：

```bash
ros2 topic pub --once /cmd_vel geometry_msgs/msg/Twist \
  "{linear: {x: 0.05}, angular: {z: 0.0}}"
```

两轮都应使车辆向前。再发送：

```bash
ros2 topic pub --once /cmd_vel geometry_msgs/msg/Twist \
  "{linear: {x: 0.0}, angular: {z: 0.3}}"
```

ROS 坐标约定中，正 `angular.z` 应使车辆逆时针左转。

### 18.4 检查里程计

向前推动或低速控制车辆：

```bash
ros2 topic echo /wheel/odom
```

- 向前时 `/wheel/odom` 的 `twist.twist.linear.x` 应为正。
- 直行时 `/wheel/odom` 的 `twist.twist.angular.z` 应接近零。
- 原地左转时 `/imu/data` 的 `angular_velocity.z` 应为正。

方向错误时调整 `base_driver.yaml` 中四个 sign 参数，不要修改 `wheel_separation: 0.150`。

启动 `robot_bringup.launch.py` 后，再检查融合结果：

```bash
ros2 topic echo /odom
ros2 run tf2_ros tf2_echo odom base_footprint
```

---

## 19. 键盘控制建图

### 19.1 树莓派启动雷达

```bash
source ~/Robot_Car/install/setup.bash
ros2 launch car_lidar_driver c1.launch.py \
  serial_port:=/dev/ttyUSB0
```

保持该终端运行，并确认：

```bash
ros2 topic hz /scan
```

### 19.2 树莓派启动底盘、模型与 SLAM

另开树莓派终端：

```bash
source ~/Robot_Car/install/setup.bash
ros2 launch car_navigation mapping.launch.py \
  base_port:=/dev/ttyS3
```

该命令会启动：

- STM32 串口底盘节点
- `robot_state_publisher`
- `robot_localization` EKF
- SLAM Toolbox

雷达由 19.1 节的独立功能包提供，不属于该 launch。

### 19.3 虚拟机启动 RViz

```bash
source ~/Robot_Car/install/setup.bash
ros2 launch car_navigation rviz.launch.py
```

RViz 中：

- Fixed Frame 应为 `map`。
- Map 应订阅 `/map`。
- LaserScan 应订阅 `/scan`。
- RobotModel 应从 Topic `/robot_description` 获取模型。

此时真实小车移动后，RViz 模型会同步移动。完整关系为：

```text
slam_toolbox 发布 map → odom
robot_localization 发布 odom → base_footprint
robot_state_publisher 发布 base_footprint → base_link → 各部件
car_base_driver 发布左右轮 joint_states
```

### 19.4 虚拟机启动键盘节点

```bash
source /opt/ros/humble/setup.bash
ros2 run teleop_twist_keyboard teleop_twist_keyboard \
  --ros-args -r cmd_vel:=/cmd_vel
```

先使用很低的线速度和角速度。键盘节点终端中通常可以用对应按键降低速度。保持缓慢、平稳行驶，尽量形成闭环路线，避免快速旋转导致雷达匹配失败。

### 19.5 保存地图

树莓派另开终端：

```bash
mkdir -p ~/maps
ros2 run nav2_map_server map_saver_cli -f ~/maps/my_map
```

成功后应生成：

```text
~/maps/my_map.yaml
~/maps/my_map.pgm
```

确认文件存在：

```bash
ls -lh ~/maps/my_map.*
```

保存完成后，先停止键盘节点，再停止建图 launch。

---

## 20. 使用已有地图自主导航

### 20.1 树莓派启动雷达

```bash
source ~/Robot_Car/install/setup.bash
ros2 launch car_lidar_driver c1.launch.py \
  serial_port:=/dev/ttyUSB0
```

### 20.2 树莓派启动底盘、模型与 Nav2

不要同时运行建图 launch。另开树莓派终端执行：

```bash
source ~/Robot_Car/install/setup.bash
ros2 launch car_navigation navigation.launch.py \
  map:="$HOME/maps/my_map.yaml" \
  base_port:=/dev/ttyS3
```

### 20.3 虚拟机启动 RViz 并设置初始位置

```bash
source ~/Robot_Car/install/setup.bash
ros2 launch car_navigation rviz.launch.py
```

在 RViz 中使用 `2D Pose Estimate`：

1. 在地图中点击小车真实所在位置。
2. 按住鼠标拖动箭头，指定真实朝向。
3. 观察雷达点是否与地图墙面重合。

AMCL 初始定位完成前，不要发送导航目标。

### 20.4 在终端输入 x、y 导航

虚拟机另开终端：

```bash
source ~/Robot_Car/install/setup.bash
ros2 run car_control_tools terminal_goal
```

只指定位置：

```text
1.2 -0.5
```

同时指定最终朝向：

```text
1.2 -0.5 90
```

坐标单位为米，角度单位为度，坐标均属于 RViz 中的 `map` 坐标系。

### 20.5 观察运行状态

```bash
ros2 action info /navigate_to_pose
```

```bash
ros2 topic echo /cmd_vel
```

```bash
ros2 topic hz /odom
```

```bash
ros2 topic hz /scan
```

---

## 21. 常见问题排查

### 21.1 RViz 能看到模型，但模型不移动

检查：

```bash
ros2 topic echo /odom --once
ros2 topic echo /wheel/odom --once
ros2 topic echo /imu/data --once
ros2 run tf2_ros tf2_echo odom base_footprint
```

如果 `/wheel/odom` 或 `/imu/data` 不更新，检查 `car_base_driver` 与串口遥测；如果它们正常但 `/odom` 或 TF 不更新，检查 `/ekf_filter_node`。如果 TF 正常但 RViz 不动，确认 Fixed Frame 为 `map`，并检查是否存在 `map → odom`。

### 21.2 joint_state_publisher 一直等待

整车运行时不需要 `joint_state_publisher`。左右轮状态由 `car_base_driver` 发布：

```bash
ros2 topic echo /joint_states
```

`joint_state_publisher` 只用于第 11 章单独显示模型。

### 21.3 雷达有 /scan，但 RViz 不显示

```bash
ros2 topic echo /scan --once
ros2 run tf2_ros tf2_echo base_link laser_frame
```

确认 `/scan.header.frame_id` 为 `laser_frame`，并确认 TF 存在。

### 21.4 小车左右转向相反

保持运动学公式不变：

```text
left  = linear - angular × 0.150 / 2
right = linear + angular × 0.150 / 2
```

只修改 `base_driver.yaml` 中对应的 `command_sign` 或 `feedback_sign`。

### 21.5 Nav2 不发布 /cmd_vel

```bash
ros2 lifecycle nodes
ros2 action info /navigate_to_pose
ros2 topic echo /amcl_pose --once
```

常见原因：

- 尚未在 RViz 设置初始位置。
- AMCL 激光点与地图没有重合。
- TF 链缺失。
- Nav2 节点未进入 active 状态。
- 目标位于障碍物或地图未知区域。

### 21.6 同时出现两个 map → odom

建图和导航被同时启动。只保留一个：

- 建图时运行 `mapping.launch.py`。
- 使用已有地图时运行 `navigation.launch.py`。

### 21.7 串口 Permission denied

```bash
sudo usermod -aG dialout "$USER"
```

注销并重新登录后检查：

```bash
groups
ls -l /dev/ttyS3 /dev/ttyUSB0
```

### 21.8 找不到 xacro

```bash
sudo apt install ros-humble-xacro
```

### 21.9 找不到 Python serial

```bash
sudo apt install python3-serial
python3 -c "import serial; print(serial.__version__)"
```

### 21.10 两端 ROS 2 都设置了仍无法通信

依次检查：

```bash
hostname -I
echo "$ROS_DOMAIN_ID"
echo "$ROS_LOCALHOST_ONLY"
echo "$RMW_IMPLEMENTATION"
ros2 daemon stop
ros2 daemon start
```

确保虚拟机不是 NAT 模式，并检查防火墙：

```bash
sudo ufw status
```

仅在受信任的局域网调试阶段，可以临时关闭防火墙验证是否由其导致：

```bash
sudo ufw disable
```

验证完成后应重新启用并配置合适规则：

```bash
sudo ufw enable
```

---

## 22. 最终启动顺序速查

### 建图

树莓派终端一：

```bash
ros2 launch car_lidar_driver c1.launch.py
```

树莓派终端二：

```bash
ros2 launch car_navigation mapping.launch.py
```

虚拟机终端一：

```bash
ros2 launch car_navigation rviz.launch.py
```

虚拟机终端二：

```bash
ros2 run teleop_twist_keyboard teleop_twist_keyboard
```

树莓派保存地图：

```bash
ros2 run nav2_map_server map_saver_cli -f ~/maps/my_map
```

### 导航

树莓派终端一：

```bash
ros2 launch car_lidar_driver c1.launch.py
```

树莓派终端二：

```bash
ros2 launch car_navigation navigation.launch.py \
  map:="$HOME/maps/my_map.yaml"
```

虚拟机终端一：

```bash
ros2 launch car_navigation rviz.launch.py
```

虚拟机在 RViz 中设置初始位置后，终端二：

```bash
ros2 run car_control_tools terminal_goal
```

整个项目中，左右轮中心距离始终统一为 `0.150 m`，左右轮在模型中的 Y 坐标始终为 `+0.075 m` 和 `-0.075 m`。

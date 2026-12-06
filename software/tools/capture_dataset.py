import os
import sys
import select
from datetime import datetime

import cv2
import rclpy

from rclpy.node import Node
from sensor_msgs.msg import Image
from cv_bridge import CvBridge


class AIEBCameraCapture(Node):

    def __init__(self):
        super().__init__('aieb_camera_capture')

        self.bridge = CvBridge()
        self.latest_image = None

        # New photographs go to the repository dataset by default; override with
        # the output_dir parameter or the SPARKYEYE_ROOT environment variable.
        root = os.path.expanduser(os.environ.get('SPARKYEYE_ROOT', '~/SparkyEye'))
        self.declare_parameter(
            'output_dir', os.path.join(root, 'datasets', 'aieb', 'images')
        )
        self.output_dir = os.path.expanduser(
            self.get_parameter('output_dir').value
        )

        os.makedirs(self.output_dir, exist_ok=True)

        self.subscription = self.create_subscription(
            Image,
            '/camera/camera/color/image_raw',
            self.image_callback,
            10
        )

        self.get_logger().info('AIEB Dataset Capture Started')
        self.get_logger().info('Waiting for camera images...')
        self.get_logger().info('Press ENTER to save an image.')
        self.get_logger().info('Type q and press ENTER to quit.')

    def image_callback(self, msg):
        try:
            self.latest_image = self.bridge.imgmsg_to_cv2(
                msg,
                desired_encoding='bgr8'
            )

        except Exception as error:
            self.get_logger().error(str(error))

    def save_image(self):

        if self.latest_image is None:
            self.get_logger().warning(
                'No camera image received yet.'
            )
            return

        filename = datetime.now().strftime(
            'aieb_%Y%m%d_%H%M%S_%f.jpg'
        )

        filepath = os.path.join(
            self.output_dir,
            filename
        )

        success = cv2.imwrite(filepath, self.latest_image)

        if success:
            self.get_logger().info(
                f'IMAGE SAVED: {filepath}'
            )
        else:
            self.get_logger().error(
                'Failed to save image.'
            )


def main():

    rclpy.init()

    node = AIEBCameraCapture()

    try:

        while rclpy.ok():

            rclpy.spin_once(node, timeout_sec=0.05)

            # Check terminal input without blocking ROS callbacks
            ready, _, _ = select.select(
                [sys.stdin], [], [], 0
            )

            if ready:

                command = sys.stdin.readline().strip().lower()

                if command == 'q':
                    break

                elif command == '':
                    node.save_image()

                elif command == 's':
                    node.save_image()

    except KeyboardInterrupt:
        pass

    finally:
        node.destroy_node()
        rclpy.shutdown()


if __name__ == '__main__':
    main()

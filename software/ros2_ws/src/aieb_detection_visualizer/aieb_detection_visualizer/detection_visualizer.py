
import rclpy
from rclpy.node import Node
from rclpy.qos import qos_profile_sensor_data

from sensor_msgs.msg import Image
from vision_msgs.msg import Detection2DArray
from cv_bridge import CvBridge

import cv2


class DetectionVisualizer(Node):

    def __init__(self):
        super().__init__('aieb_detection_visualizer')

        self.bridge = CvBridge()
        self.detections = []

        # Minimum confidence threshold: 60%
        self.confidence_threshold = 0.60

        self.image_topic = '/camera/camera/color/image_raw'
        self.detection_topic = '/aieb/detections'
        self.output_topic = '/aieb/detections/image'

        self.image_sub = self.create_subscription(
            Image,
            self.image_topic,
            self.image_callback,
            qos_profile_sensor_data
        )

        self.detection_sub = self.create_subscription(
            Detection2DArray,
            self.detection_topic,
            self.detection_callback,
            10
        )

        self.image_pub = self.create_publisher(
            Image,
            self.output_topic,
            10
        )

        self.get_logger().info('AIEB Detection Visualizer started')
        self.get_logger().info(
            f'Confidence threshold: {self.confidence_threshold * 100:.0f}%'
        )
        self.get_logger().info(f'Camera: {self.image_topic}')
        self.get_logger().info(f'Detections: {self.detection_topic}')
        self.get_logger().info(f'Visual output: {self.output_topic}')

    def detection_callback(self, msg):
        self.detections = msg.detections

    def image_callback(self, msg):
        try:
            frame = self.bridge.imgmsg_to_cv2(
                msg,
                desired_encoding='bgr8'
            )

            height, width = frame.shape[:2]

            for detection in self.detections:

                if not detection.results:
                    continue

                result = detection.results[0]
                class_name = result.hypothesis.class_id
                confidence = result.hypothesis.score

                # Filter detections below 60%
                if confidence < self.confidence_threshold:
                    continue

                center_x = detection.bbox.center.position.x
                center_y = detection.bbox.center.position.y
                box_width = detection.bbox.size_x
                box_height = detection.bbox.size_y

                x1 = int(center_x - box_width / 2)
                y1 = int(center_y - box_height / 2)
                x2 = int(center_x + box_width / 2)
                y2 = int(center_y + box_height / 2)

                x1 = max(0, min(x1, width - 1))
                y1 = max(0, min(y1, height - 1))
                x2 = max(0, min(x2, width - 1))
                y2 = max(0, min(y2, height - 1))

                color = (0, 255, 0)

                cv2.rectangle(
                    frame,
                    (x1, y1),
                    (x2, y2),
                    color,
                    2
                )

                label = f'{class_name}: {confidence * 100:.1f}%'

                cv2.putText(
                    frame,
                    label,
                    (x1, max(y1 - 10, 20)),
                    cv2.FONT_HERSHEY_SIMPLEX,
                    0.6,
                    color,
                    2
                )

            output_msg = self.bridge.cv2_to_imgmsg(
                frame,
                encoding='bgr8'
            )

            output_msg.header = msg.header
            self.image_pub.publish(output_msg)

        except Exception as error:
            self.get_logger().error(
                f'Visualisation error: {error}'
            )


def main(args=None):
    rclpy.init(args=args)

    node = DetectionVisualizer()

    try:
        rclpy.spin(node)
    except KeyboardInterrupt:
        pass
    finally:
        node.destroy_node()
        rclpy.shutdown()


if __name__ == '__main__':
    main()


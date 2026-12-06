import os
import sys

import rclpy
from rclpy.node import Node
from rclpy.qos import qos_profile_sensor_data

import torch
import cv2
import numpy as np

from sensor_msgs.msg import Image
from vision_msgs.msg import (
    Detection2D,
    Detection2DArray,
    ObjectHypothesisWithPose,
)
from cv_bridge import CvBridge


# Repository root; override with the SPARKYEYE_ROOT environment variable or the
# checkpoint / yolov5_repo parameters.
SPARKYEYE_ROOT = os.path.expanduser(os.environ.get('SPARKYEYE_ROOT', '~/SparkyEye'))


class AIEBYoloInferenceNode(Node):

    def __init__(self):
        super().__init__('aieb_yolo_inference_node')

        self.declare_parameter(
            'checkpoint',
            os.path.join(SPARKYEYE_ROOT, 'models', 'aieb_fp32.pt')
        )
        self.declare_parameter(
            'yolov5_repo',
            os.path.join(SPARKYEYE_ROOT, 'software', 'training', 'yolov5')
        )
        self.declare_parameter(
            'image_topic',
            '/camera/camera/color/image_raw'
        )
        self.declare_parameter(
            'detection_topic',
            '/aieb/detections'
        )
        self.declare_parameter('image_size', 640)
        self.declare_parameter('confidence_threshold', 0.25)
        self.declare_parameter('iou_threshold', 0.45)

        checkpoint = self.get_parameter('checkpoint').value
        yolov5_repo = self.get_parameter('yolov5_repo').value
        image_topic = self.get_parameter('image_topic').value
        detection_topic = self.get_parameter('detection_topic').value

        self.image_size = self.get_parameter('image_size').value
        self.conf_threshold = self.get_parameter(
            'confidence_threshold'
        ).value
        self.iou_threshold = self.get_parameter('iou_threshold').value

        # Use the existing YOLOv5 repository without modifying it.
        sys.path.insert(0, yolov5_repo)

        from models.experimental import attempt_load
        from utils.augmentations import letterbox
        from utils.general import non_max_suppression, scale_boxes

        self.letterbox = letterbox
        self.non_max_suppression = non_max_suppression
        self.scale_boxes = scale_boxes

        # CPU-only model loading.
        self.device = torch.device('cpu')

        self.get_logger().info(
            f'Loading YOLOv5 checkpoint: {checkpoint}'
        )

        self.model = attempt_load(
            checkpoint,
            device=self.device
        )
        self.model.eval()

        self.names = self.model.names
        self.stride = int(self.model.stride.max())

        self.bridge = CvBridge()

        self.detection_publisher = self.create_publisher(
            Detection2DArray,
            detection_topic,
            10
        )

        self.image_subscription = self.create_subscription(
            Image,
            image_topic,
            self.image_callback,
            qos_profile_sensor_data
        )

        self.get_logger().info('YOLOv5 model loaded successfully.')
        self.get_logger().info('Inference device: CPU')
        self.get_logger().info(f'Classes: {len(self.names)}')
        self.get_logger().info(f'Image input: {image_topic}')
        self.get_logger().info(f'Detection output: {detection_topic}')
        self.get_logger().info('Waiting for camera images...')

    def image_callback(self, msg):

        try:
            # Convert ROS image to OpenCV BGR image.
            frame = self.bridge.imgmsg_to_cv2(
                msg,
                desired_encoding='bgr8'
            )

            # YOLOv5 preprocessing.
            image = self.letterbox(
                frame,
                new_shape=self.image_size,
                auto=False,
                stride=self.stride
            )[0]

            image = image[:, :, ::-1].transpose(2, 0, 1)
            image = np.ascontiguousarray(image)

            image_tensor = torch.from_numpy(image).to(self.device)
            image_tensor = image_tensor.float() / 255.0
            image_tensor = image_tensor.unsqueeze(0)

            # CPU inference.
            with torch.inference_mode():
                prediction = self.model(image_tensor)[0]

            # Confidence filtering and non-maximum suppression.
            detections = self.non_max_suppression(
                prediction,
                conf_thres=self.conf_threshold,
                iou_thres=self.iou_threshold,
                max_det=100
            )

            detection_array = Detection2DArray()
            detection_array.header = msg.header

            for detection in detections:

                if detection is None or len(detection) == 0:
                    continue

                # Convert boxes to original camera image coordinates.
                detection[:, :4] = self.scale_boxes(
                    image_tensor.shape[2:],
                    detection[:, :4],
                    frame.shape
                ).round()

                for *xyxy, confidence, class_id in detection:

                    x1, y1, x2, y2 = [
                        float(value.item()) for value in xyxy
                    ]

                    confidence_value = float(confidence.item())
                    class_index = int(class_id.item())

                    if isinstance(self.names, dict):
                        class_name = self.names[class_index]
                    else:
                        class_name = self.names[class_index]

                    ros_detection = Detection2D()
                    ros_detection.header = msg.header

                    hypothesis = ObjectHypothesisWithPose()
                    hypothesis.hypothesis.class_id = class_name
                    hypothesis.hypothesis.score = confidence_value

                    ros_detection.results.append(hypothesis)

                    ros_detection.bbox.center.position.x = (
                        x1 + x2
                    ) / 2.0
                    ros_detection.bbox.center.position.y = (
                        y1 + y2
                    ) / 2.0

                    ros_detection.bbox.size_x = x2 - x1
                    ros_detection.bbox.size_y = y2 - y1

                    detection_array.detections.append(ros_detection)

            self.detection_publisher.publish(detection_array)

        except Exception as error:
            self.get_logger().error(
                f'Image inference failed: {error}'
            )


def main(args=None):

    rclpy.init(args=args)

    node = AIEBYoloInferenceNode()

    try:
        rclpy.spin(node)
    except KeyboardInterrupt:
        pass
    finally:
        node.destroy_node()
        rclpy.shutdown()


if __name__ == '__main__':
    main()

from setuptools import setup
from glob import glob
import os

package_name = 'aieb_yolo_inference'

setup(
    name=package_name,
    version='0.0.1',
    packages=[package_name],
    data_files=[
        (
            'share/ament_index/resource_index/packages',
            ['resource/' + package_name]
        ),
        (
            'share/' + package_name,
            ['package.xml']
        ),
    ],
    install_requires=['setuptools'],
    zip_safe=True,
    maintainer='Michalis Neofytou',
    maintainer_email='nmnsystems@cytanet.com.cy',
    description='YOLOv5 CPU inference node for AI Electrician Brain',
    license='MIT',
    entry_points={
        'console_scripts': [
            'yolo_inference_node = aieb_yolo_inference.yolo_inference_node:main',
        ],
    },
)

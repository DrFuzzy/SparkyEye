from setuptools import setup

package_name = 'aieb_detection_visualizer'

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
    description='Live visualisation of AIEB YOLO detections',
    license='MIT',
    entry_points={
        'console_scripts': [
            'detection_visualizer = aieb_detection_visualizer.detection_visualizer:main',
        ],
    },
)

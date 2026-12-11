#include "opencv2/imgproc.hpp"
#include <opencv2/opencv.hpp>
#include <opencv2/highgui.hpp>
#include <iostream>
#include <vector>
#include <string>



int main () {

    cv::Mat img = cv::imread("input/shapes.png");
    cv::Mat imgGray, imgCanny, imgClone;
    std::vector<std::vector<cv::Point>> contours;
    int areamin = 1000,areamax = 50000;



    //预处理
    cv::cvtColor(img, imgGray, cv::COLOR_BGR2GRAY);
    cv::Canny(imgGray, imgCanny, 50, 150);
    cv::findContours(imgCanny, contours, cv::RETR_EXTERNAL, cv::CHAIN_APPROX_SIMPLE);


    //创建滑动条窗口
    cv::namedWindow("Area Checker", (640,200));
    cv::createTrackbar("Area Min", "Area Checker", &areamin, 100000);
    cv::createTrackbar("Area Max", "Area Checker", &areamax, 100000);


    //滑动循环
    while (true) {

        imgClone = img.clone();//重置


        for (int i = 0;i < contours.size(); i++){
            double area = contourArea(contours[i]);

            //监测面积
            if (area >= areamin && area <= areamax){
                cv::drawContours(imgClone, contours, i, cv::Scalar(0, 255, 0), 2);
                //计算图像矩
                cv::Moments m = moments(contours[i]);
                //cv::Moments是一个结构体，里面装了图像的各种几何特征
                //moments()函数会去计算这个轮廓的零阶矩（面积）、一阶矩（用于求重心）等
                if (m.m00 != 0) {//排除面积为0时
                    int cx = int(m.m10 / m.m00);
                    int cy = int(m.m01 / m.m00);
                    std::string text = std::to_string((int)area);
                    putText(imgClone, text, cv::Point(cx - 15, cy + 5),cv::FONT_HERSHEY_SIMPLEX,
                    0.6, cv::Scalar(0, 0, 255), 2);
                }
            }
        }
        imshow("Area Checker", imgClone);

        //监测退出
        char keyboard = (char)cv::waitKey(10);
        ////等待10毫秒，如在10毫秒内用户按了键盘，它就把按下的键的ASCII码返回给keyboard
        if (keyboard == 'q') {
            imwrite("output/part2_contour_area.png",imgClone);
            break;
        }
    }
    return 0;
}

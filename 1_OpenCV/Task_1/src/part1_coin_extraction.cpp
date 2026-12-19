#include "opencv2/imgproc.hpp"
#include <opencv2/opencv.hpp>
#include <opencv2/highgui.hpp>
#include <iostream>
#include <vector>
#include <string>
#include <iomanip>   //包含补零所需的头文件
#include <sstream>   //用于字符串格式化

int main()
{

    cv::Mat img = cv::imread("input/coins.png");
    cv::Mat imgClone = img.clone();
    cv::Mat imgGray, imgBlur, imgThresh/*二值化*/;



    //1图像预处理
    cv::cvtColor(img,imgGray, cv::COLOR_BGR2GRAY);
    cv::GaussianBlur(imgGray, imgBlur, cv::Size(5, 5), 0);
    //高斯核（模糊强度） x方向标准差
    /*sigmaX为0时，自动根据size反推标准差*/
    cv::adaptiveThreshold(imgBlur, imgThresh, 255, cv::ADAPTIVE_THRESH_MEAN_C, cv::THRESH_BINARY, 11, -5);
    /*灰度图 二值化图像 阈值像素（OTSU会自动分析从而忽略阈值，让0做占位符）
    最大值：符合条件的像素填入255 标志位
    THRESH_OTSU（大津法）找到让这两部分的内部差异最小、互相差异最大的值
    HRESH_BINARY_INV（反相二值化）：因为findContours找轮廓时找的是白色*/



    //=============形态学操作修复自适应二值化图像================
    //链接
    cv::Mat karnel = cv::getStructuringElement(cv::MORPH_RECT, cv::Size(5,5));
    //MORPH变形
    //高级形态学变换
    cv::morphologyEx(imgThresh, imgThresh, cv::MORPH_CLOSE, karnel);



    //2寻找轮廓
    std::vector<std::vector<cv::Point>> contours;
    cv::findContours(imgThresh, contours, cv::RETR_EXTERNAL, cv::CHAIN_APPROX_SIMPLE);
    //寻找轮廓
    //RETR_EXTERNAL：只找最外的轮廓
    //CHAIN_APPROX_SIMPLE：减少存轮廓的点



    //3轮廓提纯
    int count = 1;



    // 中位面积
    std::vector<double> areas;
    for (int i=0; i<contours.size(); i++){
         double a = cv::contourArea(contours[i]);
        if (a >= 500) areas.push_back(a);
        }
    std::sort(areas.begin(), areas.end());
    double medianArea = areas[areas.size() / 2];//其实是中位数



    ///制作数组储存数组，用来过滤hough已经处理的，避免重复
    std::vector<cv::Point2f> done;





    for (int i = 0; i < contours.size(); i++ ){

        double area = cv::contourArea(contours[i]);
        //计算面积函数
        if (area < 500) continue; //过滤

///////////////////////////////////////////////////////////


        if (area > 1.3 * medianArea) {//成块
        cv::Rect br = cv::boundingRect(contours[i]); //画一个框，圈住粘在一起的硬币
        std::vector<cv::Vec3f> circles;
        cv::HoughCircles(imgBlur(br), circles, cv::HOUGH_GRADIENT,
                     /*dp*/1, /*minDist*/70, /*param1*/120, /*param2*/45,
                     /*minR*/18, /*maxR*/70);
        //霍夫找圆
        for (int k = 0; k < circles.size(); k++) {
        int cx = br.x + cvRound(circles[k][0]);
        int cy = br.y + cvRound(circles[k][1]);

        cv::Point2f center(cx, cy);

        bool houghporce = false;
        for(auto &pt: done){
            if(cv::norm(center - pt) < 0.6f * circles[k][2]){
                houghporce = true;
                break;

            }
        }
        if(houghporce){continue;}

        //done.push_back(cv::Point2f(circles[k][0],circles[k][1]));

        int r  = cvRound(circles[k][2]);//霍夫圆检测（HoughCircles算出来的硬币半径
        cv::circle(imgClone, cv::Point(cx, cy), r, cv::Scalar(230, 224, 176), 3); // 轮廓
        cv::circle(imgClone, cv::Point(cx, cy), 4, cv::Scalar(0, 0, 255), -1);     // 圆心

        //防止越界
        int x0 = std::max(0, cx - r);
        int y0 = std::max(0, cy - r);
        int w0 = std::min(img.cols - x0, 2 * r);
        int h0 = std::min(img.rows - y0, 2 * r);
        if (w0 <= 0 || h0 <= 0) continue;

        cv::Mat imgCrop = img(cv::Rect(x0, y0, w0, h0));

        std::stringstream ss;
        ss << "output/part1_coin_" << std::setfill('0') << std::setw(2) << count << ".png";
        cv::imwrite(ss.str(), imgCrop);
        count++;

        done.push_back(center);

         }
         continue;
        }
//////////////////////////////////////////////////////////////

        //确定硬币中心
        cv::Point2f center;//浮点类型坐标
        float rad;//半径
        cv::minEnclosingCircle(contours[i], center, rad);
        ////根据轮廓，找到圆心和半径

        bool houghporce = false;
        for(auto &pt: done){
            if(cv::norm(center - cv::Point2f(pt.x, pt.y))<25.0f){
                houghporce = true;
                break;

            }
        }
        if(houghporce){continue;}
        //done.push_back(center);




        //截硬币，以便处理
        cv::Rect rect = boundingRect(contours[i]);
        //boundingRect用来算出一个能把该硬币的轮廓刚好框住的最小矩形
        //返回值Rect类型（包含x,y,width,height）

        int x = std::max(0, rect.x);
        int y = std::max(0, rect.y);
        int w = std::min(img.cols - x, rect.width);
        int h = std::min(img.rows - y, rect.height);
        /*留白，防止超出图片边界程序崩溃*/


        //反光会把硬币的二值区域打碎
        if (w < 60 || h < 60) continue;
        if ((double)std::max(w, h) / std::min(w, h) > 1.3) continue;
        //利用长宽比排除错误硬币

        //ROI截取图片
        cv::Mat imgCrop = img(cv::Rect(x, y, w, h));


        //生成每个硬币的矩形截取图
        std::stringstream ss;//字符串流对象
        ss << "output/part1_coin_" << std::setfill('0') << std::setw(2) << count << ".png";
        //td::setfill('0') << std::setw(2）格式控制符号
        //Set Width（设置宽度）
        //Set Fill（设置填充字符）
        cv::imwrite(ss.str(), imgCrop);


        //画外轮廓
        cv::drawContours(imgClone, contours, i, cv::Scalar(230, 224, 176), 3);





        //绘图
        cv::circle(imgClone, center, 4, cv::Scalar(0, 0, 255), -1);
        /*画圆函数 图 位置 半径 颜色 线宽（-1指的是完全填充）*/

        done.push_back(center);


        count++;
    }
    cv::imwrite("output/part1_coins_result.png", imgClone);
    return 0;
}

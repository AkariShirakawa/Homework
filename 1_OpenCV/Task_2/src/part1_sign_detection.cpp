#include <opencv2/imgcodecs.hpp>
#include <opencv2/highgui.hpp>
#include <opencv2/imgproc.hpp>
#include <iostream>
#include <vector>
#include <string>
#include <algorithm>


int main() {

    for (int i = 1; i <= 3; i++) {//输入图像
        std::string path = "images/test" + std::to_string(i) + ".png";
        cv::Mat img = cv::imread(path);


        //转HSV
        cv::Mat imgHSV;
        cv::cvtColor(img, imgHSV, cv::COLOR_BGR2HSV);

        //定义蓝绿阈值
        cv::Scalar lowerBlue(100, 100, 50), upperBlue(130, 255, 255);
        cv::Scalar lowerGreen(60, 100, 120), upperGreen(95, 255, 255);

        //黑白掩码
        cv::Mat maskBlue, maskGreen;
        cv::inRange(imgHSV, lowerBlue, upperBlue, maskBlue);
        cv::inRange(imgHSV, lowerGreen, upperGreen, maskGreen);
        /*cv::inRange(原图, 下限, 上限, 输出图)
        它会把在这个颜色范围内的像素变白，不在的变黑*/

        //闭运算填洞
        //闭运算就是先膨胀后腐蚀（形态学操作），用来填平填平目标内部的洞
        cv::Mat kernel = cv::getStructuringElement(cv::MORPH_RECT, cv::Size(5, 5));
        /*制作结构元素
        cv::Mat kernel定义一个结构元素变量
        cv::getStructuringElement：制作结构元素的函数
        cv::MORPH_RECT：形状。RECT矩形 CROSS十字形 ELLIPSE椭圆形
        cv::Size(5, 5)：结构元素大小。是一个5x5像素方阵*/
        //执行闭运算
        cv::morphologyEx(maskBlue, maskBlue, cv::MORPH_CLOSE, kernel);//处理蓝色掩码
        cv::morphologyEx(maskGreen, maskGreen, cv::MORPH_CLOSE, kernel);//处理绿色掩码
        /*cv::morphologyEx：形态学（Morphology）操作万能函数
        输入图像
        输出图像
        覆盖旧的
        cv::MORPH_CLOSE：代表闭运算
        结构元素*/


        //数组循环处理，减少代码重复
        cv::Mat masks[2] = {maskBlue, maskGreen};
        std::string colors[2] = {"blue", "green"};

        //找轮廓和拉正变形
        for (int n = 0; n < 2; n++){

            cv::Mat imgClone = img.clone();

            std::vector<std::vector<cv::Point>> contours;
            cv::findContours(masks[n], contours, cv::RETR_EXTERNAL, cv::CHAIN_APPROX_SIMPLE);

            for (int j = 0; j < contours.size(); j++) {

                double area = cv::contourArea(contours[j]);
                if (area < 1500) continue; //面积过滤

                std::vector<cv::Point> approx;//向量容器，多边形边界，压缩轮廓点
                double len = cv::arcLength(contours[j], true);
                //测量轮廓长度
                /*
                cv::arcLength(轮廓,bool是否闭合):把轮廓里所有相邻点之间的距离加起来，算出一圈的总长
                bool 轮廓是否闭合
                （首尾相连）。如果不闭合，它就不会算最后一条边。
                后面简化轮廓时，根据轮廓本身的大小来定简化程度*/
                cv::approxPolyDP(contours[j], approx, 0.02 * len, true);
                /*多边形逼近cv::approxPolyDP(输入轮廓, 输出结果, 精度阈值, 是否闭合)
                误差不超过整个轮廓周长的 2%*/



                /*approxPolyDP提取出的角点顺序是随机的，而cv::getPerspectiveTransform 这个函数需要严格遵守顺序
                所以我们需要排序*/
                if (approx.size() == 4) {

                    cv::Point2f p[4];//点数组
                    for (int k = 0; k < 4; k++) p[k] = approx[k];

                    int tl = 0, br = 0;//点的索引 左上 右下
                    for (int k = 1; k < 4; k++) {
                        if (p[k].x + p[k].y < p[tl].x + p[tl].y) tl = k;
                        if (p[k].x + p[k].y > p[br].x + p[br].y) br = k;
                    }

                    int tr = 0, bl = 0;//找右上，左下
                    int a = -1, b = -1;
                    for (int k = 0; k < 4; k++) {
                        if (k != tl && k != br) {
                            if (a < 0) a = k;
                            else b = k;
                        }
                    }
                    if (p[a].x > p[b].x) { tr = a; bl = b; }
                    else                 { tr = b; bl = a; }

                    // 透视变换顺序
                    cv::Point2f src[4] = { p[tl], p[tr], p[br], p[bl] };


                /////////////////// 动态计算宽高 ///////////////////////
                    // 计算原图四条边的长度
                    float w1 = cv::norm(src[0] - src[1]); // 上边宽
                    float w2 = cv::norm(src[3] - src[2]); // 下边宽
                    float h1 = cv::norm(src[0] - src[3]); // 左边高
                    float h2 = cv::norm(src[1] - src[2]); // 右边高
                    /*cv::norm(src[0] - src[1])：
                    src[0] 是左上角坐标(x1, y1)，src[1]是右上角坐标(x2, y2)
                    相减得到 (x1-x2, y1-y2)。
                    cv::norm计算了两点距离*/

                    //取最大宽和最大高，保证图像完整
                    float max_w = std::max(w1, w2);
                    float max_h = std::max(h1, h2);

                    cv::Point2f dst[4] = {
                        {0.0f, 0.0f},
                        {max_w, 0.0f},
                        {max_w, max_h},
                        {0.0f, max_h}
                    };

                    // 透视变换
                    cv::Mat matrix = cv::getPerspectiveTransform(src, dst);
                    /*cv::getPerspectiveTransform(源点, 目标点)
                    返回一个3x3的数学矩阵matrix（变换矩阵）*/
                    cv::Mat imgWarp;
                    cv::warpPerspective(img, imgWarp, matrix, cv::Size((int)max_w, (int)max_h));
                    /*cv::warpPerspective(原图, 输出图, 变换矩阵, 输出图大小/尺寸)*/
                //////////////////////////////////////////////////////



                    std::string Path = colors[n] + "/part1_" + colors[n] + "_" + std::to_string(i) + ".png";
                    cv::imwrite(Path, imgWarp);


                    //在原图上框出指示牌
                    for (int k = 0; k < 4; k++)
                    cv::line(imgClone, approx[k], approx[(k + 1) % 4], cv::Scalar(0, 0, 255), 3);
                    //保存带框图
                    std::string PathF = colors[n] + "/part1_frame_" + colors[n] + "_" + std::to_string(i) + ".png";
                    cv::imwrite(PathF, imgClone);

                }
            }


        }
    }
    return 0;
}

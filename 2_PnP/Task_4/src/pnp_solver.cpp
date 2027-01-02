#include <opencv2/opencv.hpp>
#include "armor_extend.hpp"
#include <iostream>
#include <string>
#include <cmath>

int main(int argc, char** argv)
{
    //Task_3
    std::string videoPath = "../../1_OpenCV/Task_3/videos/armor.avi";
    if (argc > 1) {//!
        videoPath = argv[1];
    }

    cv::VideoCapture iscap(videoPath);
    if (!iscap.isOpened()) {
        return -1;
    }

    cv::Mat imgframe;
    int frameid = 0;

    //====== PnP需要的已知量==========================================================================

    //1相机内参K
    cv::Mat cameraMatrix = (cv::Mat_<double>(3, 3) <<
        1809.584143903192,    0.0,               727.7179257565464,
        0.0,                  1808.2242910714954, 529.3493960104993,
        0.0,                  0.0,               1.0);
    //cv::Mat_<double>(3, 3)创建一个3×3每个元素都是double的矩阵

    //2畸变系数D（k1, k2, p1, p2, k3）
    cv::Mat distCoeffs = (cv::Mat_<double>(1, 5) <<
        -0.08695602957813783, 0.20527197015284263,
         0.001896806425535351, 0.001008791390232495, 0.0);
    //k1k2k3：径向畸变（桶形/枕形）p1p2：切向畸变（镜头和传感器没完全平行）

    //3装甲板4个灯条端点的3围坐标，mm
    std::vector<cv::Point3f> objPts = {
        {-67.5f, -28.0f, 0.0f},   //左灯条上端
        {-67.5f,  28.0f, 0.0f},   //左灯条下端
        { 67.5f,  28.0f, 0.0f},   //右灯条下端
        { 67.5f, -28.0f, 0.0f}    //右灯条上端
    };
    //==============================================================================================
    double fps = iscap.get(cv::CAP_PROP_FPS);//读帧率
    int delay = (int)1000.0 /fps;



    while (iscap.read(imgframe)) {//不停读真
        cv::Mat imgmask;
        DetectResult result = runDetect(imgframe, 2, imgmask); //红蓝都检测
        //std::cout << "nowframe：" << frameid << std::endl;

        cv::Mat imgshow = imgframe.clone();
        for (int i = 0; i < result.temarmor.size(); i++) {
            std::vector<cv::Point2f> points = ordercorners(result.temarmor[i]);



            //--------------------PnP---------------------------------------------------------------
            cv::Mat rvec, tvec;//旋转向量 平移向量
            cv::solvePnP(objPts, points, cameraMatrix, distCoeffs,rvec, tvec, false, cv::SOLVEPNP_ITERATIVE);
            /*objPts：4个3D装甲板坐标，mm
            points：4个2D点
            cameraMatrix：相机内参 K（焦距、光心）。
            distCoeffs：畸变系数
            rvec：输出，旋转向量
            tvec：输出，平移向量
            false：useExtrinsicGuess，是否用传入的 rvec/tvec false 表示不用 从零开始
            cv::SOLVEPNP_ITERATIVE：求解方法  ITERATIVE 迭代法*/

            // 重投影误差
            std::vector<cv::Point2f> proj;
            cv::projectPoints(objPts, rvec, tvec, cameraMatrix, distCoeffs, proj);
            double sum = 0.0;
            for (int k = 0; k < 4; k++) {
                double dx = proj[k].x - points[k].x;
                double dy = proj[k].y - points[k].y;
                sum += std::sqrt(dx * dx + dy * dy);
            }
            double meanErr = sum / 4.0;





            //=====IPPE和solvePnPGeneric处理多解=====
            std::vector<cv::Mat> rvecs, tvecs;//容器存多接
            std::vector<double> reprErrs;
            int nSol = cv::solvePnPGeneric(objPts, points, cameraMatrix, distCoeffs,
                                           rvecs, tvecs, false, cv::SOLVEPNP_IPPE,
                                           cv::noArray(), cv::noArray(), reprErrs);
                                            //所有候选解都写进rvecs、tvecs
            // 筛选：必须在相机前方(z>0)，且重投影误差最小
            int best = -1;
            double bestErr = 1e9;//最小误差//!
            for (int s = 0; s < nSol; s++) {
                if (tvecs[s].at<double>(2, 0) <= 0.0) continue;
                if (reprErrs[s] < bestErr) {
                    bestErr = reprErrs[s];
                    best = s;
                }
            }

            //每30帧对比一次//!
            if (1) {
                std::cout << "--- IPPE frame " << frameid<< " solutions=" << nSol << " ---" << std::endl;std::cout << "ITER: rvec=["
                          << rvec.at<double>(0,0) << ","
                          << rvec.at<double>(1,0) << ","
                          << rvec.at<double>(2,0) << "] tvec=["
                          << tvec.at<double>(0,0) << ","
                          << tvec.at<double>(1,0) << ","
                          << tvec.at<double>(2,0) << "] err="
                          << meanErr << std::endl;

                for (int s = 0; s < nSol; s++) {std::cout << "IPPE" << s << ": rvec=["
                              << rvecs[s].at<double>(0,0) << ","
                              << rvecs[s].at<double>(1,0) << ","
                              << rvecs[s].at<double>(2,0) << "] tvec=["
                              << tvecs[s].at<double>(0,0) << ","
                              << tvecs[s].at<double>(1,0) << ","
                              << tvecs[s].at<double>(2,0) << "] err="
                              << reprErrs[s] << std::endl;
                }
                std::cout << "chosen = " << best<< " (err=" << bestErr << ")" << std::endl;
            }





            // =====5rvec 旋转矩阵  欧拉角 ==============
            cv::Mat R;
            cv::Rodrigues(rvec, R);// 旋转向量展开变3x3旋转矩阵
            //R=Rz(yaw)*Ry(pitch)*Rx(roll)
            double pitch = std::asin(-R.at<double>(2, 0));
            double roll  = std::atan2(R.at<double>(2, 1), R.at<double>(2, 2));
            double yaw   = std::atan2(R.at<double>(1, 0), R.at<double>(0, 0));
            double rollDeg  = roll  * 180.0/CV_PI;
            double pitchDeg = pitch * 180.0/CV_PI;
            double yawDeg   = yaw   * 180.0/CV_PI;


            //===== 6 projectPoints 可视化验收 ==============
            const float axisLen = 60.0f;   //轴长60mm
            //沿x、y、z各延伸60mm，得到三个轴端点
            std::vector<cv::Point3f> axisPts = {
                {0.0f, 0.0f, 0.0f},        //原点
                {axisLen, 0.0f, 0.0f},     //x轴端点
                {0.0f, axisLen, 0.0f},     //y轴端点
                {0.0f, 0.0f, axisLen}      //z轴端点
            };
            std::vector<cv::Point2f> axisProj;//3D 轴投影回图像
            cv::projectPoints(axisPts, rvec, tvec, cameraMatrix, distCoeffs, axisProj);

            cv::Point o (cvRound(axisProj[0].x), cvRound(axisProj[0].y));
            cv::Point xp(cvRound(axisProj[1].x), cvRound(axisProj[1].y));
            cv::Point yp(cvRound(axisProj[2].x), cvRound(axisProj[2].y));
            cv::Point zp(cvRound(axisProj[3].x), cvRound(axisProj[3].y));

            cv::line(imgshow, o, xp, cv::Scalar(0, 0, 255), 3);
            cv::line(imgshow, o, yp, cv::Scalar(0, 255, 0), 3);
            cv::line(imgshow, o, zp, cv::Scalar(255, 0, 0), 3);

            //=====右上角信息=====//cv::formatOpenCV 提供的格式化函数返回字符串
            std::string sR = cv::format("rvec: %.2f %.2f %.2f",rvec.at<double>(0,0), rvec.at<double>(1,0), rvec.at<double>(2,0));
            std::string sT = cv::format("tvec: %.1f %.1f %.1f mm",tvec.at<double>(0,0), tvec.at<double>(1,0), tvec.at<double>(2,0));
            std::string sE = cv::format("rpy: %.1f %.1f %.1f deg",rollDeg, pitchDeg, yawDeg);
            std::string sErr = cv::format("reproj: %.2f px", meanErr);

            int tx = imgframe.cols - 440;//文字靠右对其
            cv::putText(imgshow, sR,   cv::Point(tx, 40),  cv::FONT_HERSHEY_SIMPLEX, 0.7, cv::Scalar(0,255,255), 2);
            cv::putText(imgshow, sT,   cv::Point(tx, 75),  cv::FONT_HERSHEY_SIMPLEX, 0.7, cv::Scalar(0,255,255), 2);
            cv::putText(imgshow, sE,   cv::Point(tx, 110), cv::FONT_HERSHEY_SIMPLEX, 0.7, cv::Scalar(0,255,255), 2);
            cv::putText(imgshow, sErr, cv::Point(tx, 145), cv::FONT_HERSHEY_SIMPLEX, 0.7, cv::Scalar(0,255,255), 2);
            //putText(图, 文字, 起点, 字体, 字号, 颜色, 线宽)


            //打印
            if (1) {//solvePnP 输出的 rvec/tvec 默认是double， 3×1矩阵
                std::cout << "rvec = [" << rvec.at<double>(0,0) << ", "
                          << rvec.at<double>(1,0) << ", "
                          << rvec.at<double>(2,0) << "]\n";
                std::cout << "tvec = [" << tvec.at<double>(0,0) << ", "
                          << tvec.at<double>(1,0) << ", "
                          << tvec.at<double>(2,0) << "] mm"
                          << " | reprojErr = " << meanErr << " px"//越小越合理
                          << std::endl;
            }
            //--------------------------------------------------------------------------------------



            for (int k = 0; k < 4; k++) {
                cv::Point a((int)points[k].x, (int)points[k].y);
                cv::Point b((int)points[(k + 1) % 4].x, (int)points[(k + 1) % 4].y);//!!
                cv::line(imgshow, a, b, cv::Scalar(0, 255, 0), 2);
            }
        }

        cv::putText(imgshow,"frame:" + std::to_string(frameid) +" armors:" + std::to_string(result.temarmor.size()),
                    cv::Point(20, 40),cv::FONT_HERSHEY_SIMPLEX, 1.0,cv::Scalar(0, 255, 255), 2);

        cv::imshow("pnp_solver_step1", imgshow);
        if (cv::waitKey(delay) == 'q') break;

        frameid++;
    }

    iscap.release();
    cv::destroyAllWindows();
    return 0;
}

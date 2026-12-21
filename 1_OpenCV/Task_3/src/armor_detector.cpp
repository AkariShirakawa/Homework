#include <algorithm> //用min max...
#include <iostream>
#include <opencv2/core/mat.hpp>
#include <opencv2/core/types.hpp>
#include <opencv2/core/utility.hpp> //为了使用glob，来一次批量获取名字复杂的src内图片
#include <opencv2/highgui.hpp>
#include <opencv2/imgcodecs.hpp>
#include <opencv2/imgproc.hpp>
#include <opencv2/videoio.hpp>
#include <string>
#include <vector>

//==================================================================================================
// 全局参数调试
struct glovar {

  // 预处理参数
  const double PI = 3.1415926;
  // PreprocessImage
  //  int LowGray = 160;
  //  int HighGray = 250;

  double adaptmaxweight = 0.6; // 图片二值化自适应亮度最大值求阈值的权重
  double adaptmeanweight = 0.4; //...平均值...

  int colorThresh = 180; // B/R通道差掩码阈值
  double colorDiffScale = 0.75; // 颜色差阈值 = scale × 当前帧最大通道差
  double colorDiffMin = 120.0;  // 颜色差阈值下限
  double colorDiffMax = 180.0;  // 颜色差阈值上限

  cv::Mat closekernel = cv::getStructuringElement(
      cv::MORPH_RECT, cv::Size(3, 3)); // 核闭运算卷积核

  // 灯条监测
  double minSide = 1.0; // 过滤灯条阈值
  double minArea = 100.0;
  double maxArea = 20000.0;
  double minrat = 1.5; // 长宽比
  double maxrat = 20.0;
  double maxangle = 75.0;

  // 灯条配对

  // 装甲板鉴定
  double minLenRat = 0.3; // 短灯条/长灯条的长度比限定
  double maxLenRat = 1.6;
  double minDistRat = 0.7; // 两灯条中心距/平均灯条长度
  double maxDistRat = 6.0;
  double maxLineAngle = 60.0; // 两灯条中心连线与水平线的夹角上限
  double maxdiffAngle = 30.0; // 两灯条角度差，是否平行

  // 调试
  bool saveDebug = true;
  bool warpextend = true;

} GloVar;

struct light {
  cv::Point2f top, bottom, center;
  double length, width, tilt_angle;
  int color;
};

struct possibleArmor {
  light L1; // 左
  light L2; // 右
  int L1Index;
  int L2Index; // 灯条下标
  double distRat;
};

struct DetectResult {
  std::vector<light> temlights;
  std::vector<possibleArmor> temarmor;
};
//==================================================================================================

//==================================================================================================
// 01预处理   转灰度，区间二值化
cv::Mat PreprocessImage(const cv::Mat &img, const glovar &GloVar) { // 只读引用

  // 灰度
  cv::Mat imgGray, imgMask, imgThresh;
  cv::cvtColor(img, imgGray, cv::COLOR_BGR2GRAY);

  // 自适应二值化
  // cv::inRange(imgGray,cv::Scalar(GloVal.LowGray),cv::Scalar(GloVal.HighGray),imgThresh);
  double minVal, maxVal;
  cv::minMaxLoc(imgGray, &minVal, &maxVal);
  cv::Scalar meanVal = cv::mean(imgGray);
  // cv::Scalar本质是一个包含4个double的小数组，顺序通常对应BGRA四个通道。meanVal[0]是平均亮度
  double thresh =
      maxVal * GloVar.adaptmaxweight + meanVal[0] * GloVar.adaptmeanweight;
  cv::threshold(imgGray, imgThresh, thresh, 255, cv::THRESH_BINARY);

  // B/R通道差掩码
  // 利用灯条边缘存在的颜色信息，去弥补可能由于val低导致的灯条边缘暗部缺失

  std::vector<cv::Mat> channels;
  cv::split(img, channels);

  cv::Mat bluediff, reddiff, blueMask, redMask, addMask; // 通道差
  cv::subtract(channels[0], channels[2], bluediff); // 相减抵消亮度，只留颜色差异
  cv::subtract(channels[2], channels[0], reddiff);
  // uchar负数会被截断成0

  // 自适应计算颜色差阈值
  double colorThresh = GloVar.colorThresh;
  double maxB = 0, maxR = 0; // 蓝差异最大值和红差异最大值
  cv::minMaxLoc(
      bluediff, nullptr,
      &maxB); // 扫描图，找到最大值和最小值，这里nullptr表示不在乎最小值了
  cv::minMaxLoc(reddiff, nullptr, &maxR);
  colorThresh = std::clamp(GloVar.colorDiffScale * std::max(maxB, maxR),
                           GloVar.colorDiffMin, GloVar.colorDiffMax);
  // 比最强颜色弱不了太多的像素才算目标颜色

  cv::threshold(bluediff, blueMask, colorThresh, 255, cv::THRESH_BINARY);
  cv::threshold(reddiff, redMask, colorThresh, 255, cv::THRESH_BINARY);
  cv::bitwise_or(blueMask, redMask, addMask);
  // cv::bitwise_or(addMask, imgThresh,
  // imgMask);会导致灯条和整片白色背景连成大块，判超面积丢掉

  cv::Mat colorDilate;
  int k = std::max(3, (int(std::round(img.cols * 0.005)) | 1)); // 1440 宽时是 7
  // 算一个自适应的核，img.cols * 0.005就是图像宽度的0.5%，std::round
  // 四舍五入。！！！| 1这样做确保奇数（按位只能int）！！！！
  cv::dilate(addMask, colorDilate,
             cv::getStructuringElement(cv::MORPH_RECT, cv::Size(k, k)));
  // 包住过曝的空心区域，同时也会往外膨胀，这会在与白色床的连接处被合取运算，还是有一点杂质
  cv::bitwise_and(imgThresh, colorDilate, imgMask);


  // 闭运算，处理缺口
  cv::morphologyEx(imgMask, imgMask, cv::MORPH_CLOSE, GloVar.closekernel);

  return imgMask;
}

// 02提取灯条并过滤与判定颜色
std::vector<light> Findlights(const cv::Mat &img, const cv::Mat &imgMask,
                              const glovar &GloVal) {
  std::vector<light> Lights;
  std::vector<std::vector<cv::Point>> contours; // 不要2f！！
  cv::findContours(imgMask, contours, cv::RETR_EXTERNAL,
                   cv::CHAIN_APPROX_SIMPLE);

  for (int i = 0; i < contours.size(); i++) {
    cv::RotatedRect rect =
        cv::minAreaRect(contours[i]); // 找一个面积最小,可以旋转的矩形包住轮廓
    cv::Point2f pts[4];
    rect.points(pts); // 把旋转矩形的4个顶点坐标写进pts[4]

    // 四个顶点按 y 升序排列，前两点中点为 top，后两点中点为 bottom。
    for (int k = 0; k < 3; k++) {
      for (int j = 0; j < 3 - k; j++) {
        if (pts[j].y > pts[j + 1].y ||
            (pts[j].y == pts[j + 1].y && pts[j].x > pts[j + 1].x)) {
          cv::Point2f t = pts[j];
          pts[j] = pts[j + 1];
          pts[j + 1] = t;
        }
      }
    }

    // top，bottom中点
    cv::Point2f top;
    top.x = (pts[0].x + pts[1].x) * 0.5;
    top.y = (pts[0].y + pts[1].y) * 0.5;
    cv::Point2f bottom;
    bottom.x = (pts[2].x + pts[3].x) * 0.5;
    bottom.y = (pts[2].y + pts[3].y) * 0.5;

    // 求长宽
    double dx = bottom.x - top.x;
    double dy = bottom.y - top.y;
    double wdx = pts[1].x - pts[0].x;
    double wdy = pts[1].y - pts[0].y;
    double length = std::sqrt(dx * dx + dy * dy);
    double width = std::sqrt(wdx * wdx + wdy * wdy);
    if (length < GloVal.minSide || width < GloVal.minSide)
      continue;

    // 面积、长宽比过滤
    double minArea = GloVal.minArea;
    double maxArea = GloVal.maxArea;
    minArea = 0.000001 * img.cols * img.rows;
    maxArea = 0.1 * img.cols * img.rows;
    // 自适应最大值 最小值
    double area = length * width;
    if (area < minArea || area > maxArea)
      continue;
    double longSide = std::max(length, width);
    double shortSide = std::min(length, width);
    if (longSide <= GloVal.minSide)
      continue;
    if (shortSide <= GloVal.minSide)
      continue;
    double rat = longSide / shortSide;
    if (rat < GloVal.minrat || rat > GloVal.maxrat)
      continue;

    // 倾角过滤，求竖直角绝对值
    double tilt_angle =
        std::atan2(std::abs(dx), std::abs(dy)) * 180.0 / GloVal.PI;
    if (tilt_angle > GloVal.maxangle)
      continue;

    // 轮廓内 R/B 投票，判定找到灯条的颜色：遍历像素投票
    cv::Rect exframe = cv::boundingRect(contours[i]);
    // 检查图片越界问题
    cv::Rect imgRect(0, 0, img.cols, img.rows);
    cv::Rect imgOverlap = exframe & imgRect;
    if (imgOverlap.x != exframe.x || imgOverlap.y != exframe.y ||
        imgOverlap.width != exframe.width ||
        imgOverlap.height != exframe.height)
      continue;

    // long long int sumblue = 0, sumred = 0;
    // for (int x = exframe.x; x < exframe.x + exframe.width; x++) {
    //     for (int y = exframe.y; y < exframe.y + exframe.height; y++) {
    //         cv::Point2f checkPoint((float)x, (float)y);
    //         //pointPolygonTest必须要用浮点数
    //         double isinside = cv::pointPolygonTest(contours[i], checkPoint,
    //         /*不精确距离，只判断内外*/false); if (isinside < 0) continue;
    //         //像素不在灯条位置，轮廓外不统计
    //         //统计br分量
    //         cv::Vec3b pixel = img.at<cv::Vec3b>(y, x);//赋值颜色像素分量//行
    //         列 sumblue += pixel[0]; sumred += pixel[2];
    //     }
    // }

    // int color = 2;
    // if (sumred > sumblue) color = 0;
    // else if (sumblue > sumred) color = 1;
    long long int sumDiff = 0; // 所有像素 R-B的总和
    int npix = 0;              // 统计了多少个像素

    for (int x = exframe.x; x < exframe.x + exframe.width; x++) {
      for (int y = exframe.y; y < exframe.y + exframe.height; y++) {
        cv::Point2f checkPoint((float)x, (float)y);
        double isinside = cv::pointPolygonTest(contours[i], checkPoint, false);
        if (isinside < 0)
          continue;

        cv::Vec3b pixel = img.at<cv::Vec3b>(y, x);
        int diff = int(pixel[2]) - int(pixel[0]); // R-B
        sumDiff += diff;
        npix++;
      }
    }

    int color = 2;
    if (npix > 0) {
      double avgDiff = double(sumDiff) / npix;
      const double margin = 40.0;

      if (avgDiff > margin)
        color = 0;
      else if (avgDiff < -margin)
        color = 1;
    }

    // 存入过滤后的灯条信息
    light lb;
    lb.center = rect.center;
    lb.top = top;
    lb.bottom = bottom;
    lb.length = length;
    lb.width = width;
    lb.tilt_angle = tilt_angle;
    lb.color = color;

    Lights.push_back(lb);
  }
  return Lights;
}

// 03灯条两两配对
std::vector<possibleArmor> MatchLights(const std::vector<light> &Lights,
                                       const glovar &GloVar,
                                       const int &colormode) {
  std::vector<possibleArmor> possArmor;

  for (int i = 0; i < Lights.size(); i++) {
    for (int j = i + 1; j < Lights.size(); j++) {
      const light &a = Lights[i];
      const light &b = Lights[j];

      // 排除不合格颜色情况
      if (!(a.color == b.color && a.color != 2 && b.color != 2 &&
            (colormode == 2 || colormode == a.color)))
        continue;

      // 设置左右灯条
      light L1 = a;
      light L2 = b;
      int L1Index = i;
      int L2Index = j;

      if (L1.center.x > L2.center.x) {
        light t = L1;
        L1 = L2;
        L2 = t;
        int tIndex = L1Index;
        L1Index = L2Index;
        L2Index = tIndex;
      }

      // 干扰灯条拦截
      // 由两灯条四端点构造外接框，若第三根灯条的端点或中心落入其中则剔除。
      bool containOther = false;

      float minX = std::min(std::min(L1.top.x, L1.bottom.x),
                            std::min(L2.top.x, L2.bottom.x));
      float maxX = std::max(std::max(L1.top.x, L1.bottom.x),
                            std::max(L2.top.x, L2.bottom.x));
      float minY = std::min(std::min(L1.top.y, L1.bottom.y),
                            std::min(L2.top.y, L2.bottom.y));
      float maxY = std::max(std::max(L1.top.y, L1.bottom.y),
                            std::max(L2.top.y, L2.bottom.y));

      for (int k = 0; k < Lights.size(); k++) {
        if (k == i || k == j)
          continue;

        const light &other = Lights[k];
        bool centerIn = (other.center.x >= minX && other.center.x <= maxX &&
                         other.center.y >= minY && other.center.y <= maxY);
        bool topIn = (other.top.x >= minX && other.top.x <= maxX &&
                      other.top.y >= minY && other.top.y <= maxY);
        bool bottomIn = (other.bottom.x >= minX && other.bottom.x <= maxX &&
                         other.bottom.y >= minY && other.bottom.y <= maxY);
        if (centerIn || topIn || bottomIn) {
          containOther = true;
          break;
        }
      }

      if (containOther)
        continue;
      // 中心距
      double avg_L = (L1.length + L2.length) * 0.5;
      double x = L2.center.x - L1.center.x;
      double y = L2.center.y - L1.center.y;
      double dist = std::sqrt(x * x + y * y);
      double distRat = dist / avg_L;

      possibleArmor poss;
      poss.L1 = L1;
      poss.L2 = L2;
      poss.L1Index = L1Index;
      poss.L2Index = L2Index;
      poss.distRat = distRat;
      possArmor.push_back(poss);
    }
  }
  return possArmor;
}

// 04几何约束判别装甲板:用无量纲比例消除距离缩放影响
bool IsArmor(const light &L1, const light &L2, const glovar &GloVal) {

  // 太小了，一看就不合理
  if (L1.length <= 0.1 || L2.length <= 0.1)
    return false;
  // 1.长度比=短/长
  double minLen = std::min(L1.length, L2.length);
  double maxLen = std::max(L1.length, L2.length);
  double lenRat = minLen / maxLen;
  if (lenRat < GloVal.minLenRat || lenRat > GloVal.maxLenRat)
    return false;
  // 2.中心距/平均灯条长度
  double avg_L = (L1.length + L2.length) * 0.5;
  if (avg_L <= 0.001)
    return false;

  double dx = L2.center.x - L1.center.x; // 向量求距离法
  double dy = L2.center.y - L1.center.y;
  double dist = std::sqrt(dx * dx + dy * dy);
  double distRat = dist / avg_L;
  if (distRat < GloVal.minDistRat || distRat > GloVal.maxDistRat)
    return false;

  // 3. 两灯条中心连线接近水平
  double lineAngle = std::atan2(std::abs(dy), std::abs(dx)) * 180.0 / GloVal.PI;
  if (lineAngle > GloVal.maxLineAngle)
    return false;

  // 4. 两灯条自身倾角差不能太大
  double diffAngle = std::abs(L1.tilt_angle - L2.tilt_angle);
  if (diffAngle > GloVal.maxdiffAngle)
    return false;

  return true;
}

// 05 Armor 结构体与角点顺序约定
std::vector<cv::Point2f> ordercorners(const possibleArmor &poss) {
  std::vector<cv::Point2f> conners;
  conners.push_back(cv::Point2f(poss.L1.top.x, poss.L1.top.y));       // 左上
  conners.push_back(cv::Point2f(poss.L1.bottom.x, poss.L1.bottom.y)); // 左下
  conners.push_back(cv::Point2f(poss.L2.bottom.x, poss.L2.bottom.y)); // 右下
  conners.push_back(cv::Point2f(poss.L2.top.x, poss.L2.top.y));       // 右上
  return conners;
}
//==================================================================================================

// 一帧的检测管线
/*
DetectResult runDetect(const cv::Mat &img, int colormode, cv::Mat &imgMask) {
  DetectResult tem;
  imgMask = PreprocessImage(img, GloVar);
  tem.temlights = Findlights(img, imgMask, GloVar);
  std::vector<possibleArmor> poss =
      MatchLights(tem.temlights, GloVar, colormode);
  std::vector<possibleArmor> trueArmor;
  for (int i = 0; i < poss.size(); i++) {
    if (IsArmor(poss[i].L1, poss[i].L2, GloVar)) {
      trueArmor.push_back(poss[i]);
    }
  }

  tem.temarmor = trueArmor;
  return tem;
}
*/

static double armorScore(const possibleArmor& a, const glovar& g) {
  double lenMin = std::min(a.L1.length, a.L2.length);
  double lenMax = std::max(a.L1.length, a.L2.length);
  double lenRat = (lenMax > 1e-6) ? lenMin / lenMax : 0.0;

  double dx = a.L2.center.x - a.L1.center.x;
  double dy = a.L2.center.y - a.L1.center.y;
  double lineAngle = std::atan2(std::abs(dy), std::abs(dx)) * 180.0 / g.PI;
  double diffAngle = std::abs(a.L1.tilt_angle - a.L2.tilt_angle);

  double smallScore = 1.0 - std::min(1.0, std::abs(a.distRat - 2.4) / 2.0);
  double largeScore = 1.0 - std::min(1.0, std::abs(a.distRat - 4.2) / 2.0);
  double distScore = std::max(smallScore, largeScore);
  double diffScore = 1.0 - std::min(1.0, diffAngle / std::max(1.0, g.maxdiffAngle));
  double lineScore = 1.0 - std::min(1.0, lineAngle / std::max(1.0, g.maxLineAngle));

  return 0.40 * lenRat + 0.35 * distScore + 0.15 * diffScore + 0.10 * lineScore;
}

static bool armorOverlap(const possibleArmor& a, const possibleArmor& b) {
  if (a.L1Index == b.L1Index || a.L1Index == b.L2Index ||
      a.L2Index == b.L1Index || a.L2Index == b.L2Index) {
    return true;
  }

  std::vector<cv::Point2f> qa = ordercorners(a);
  std::vector<cv::Point2f> qb = ordercorners(b);
  cv::Rect ra = cv::boundingRect(qa);
  cv::Rect rb = cv::boundingRect(qb);
  cv::Rect inter = ra & rb;

  if (inter.area() <= 0) return false;
  int minArea = std::min(ra.area(), rb.area());
  return minArea > 0 && inter.area() > 0.3 * minArea;
}

static DetectResult runDetectWithConfig(const cv::Mat& img, int colormode,
                                        cv::Mat& imgMask, const glovar& cfg) {
  DetectResult tem;
  if (img.empty()) return tem;

  imgMask = PreprocessImage(img, cfg);
  tem.temlights = Findlights(img, imgMask, cfg);
  std::vector<possibleArmor> poss = MatchLights(tem.temlights, cfg, colormode);

  std::vector<possibleArmor> candidates;
  for (int i = 0; i < poss.size(); i++) {
    if (IsArmor(poss[i].L1, poss[i].L2, cfg)) {
      candidates.push_back(poss[i]);
    }
  }

  std::sort(candidates.begin(), candidates.end(),
            [&cfg](const possibleArmor& a, const possibleArmor& b) {
              return armorScore(a, cfg) > armorScore(b, cfg);
            });

  std::vector<possibleArmor> trueArmor;
  for (int i = 0; i < candidates.size(); i++) {
    bool duplicate = false;
    for (int j = 0; j < trueArmor.size(); j++) {
      if (armorOverlap(candidates[i], trueArmor[j])) {
        duplicate = true;
        break;
      }
    }
    if (!duplicate) trueArmor.push_back(candidates[i]);
  }

  tem.temarmor = trueArmor;
  return tem;
}

DetectResult runDetect(const cv::Mat& img, int colormode, cv::Mat& imgMask) {
  DetectResult result = runDetectWithConfig(img, colormode, imgMask, GloVar);
  if (!result.temarmor.empty()) return result;

  glovar relaxed = GloVar;
  relaxed.colorDiffScale = 0.35;
  relaxed.colorDiffMin = 40.0;
  relaxed.colorDiffMax = 100.0;
  relaxed.minLenRat = 0.3;
  relaxed.minDistRat = 0.6;

  cv::Mat relaxedMask;
  DetectResult retry = runDetectWithConfig(img, colormode, relaxedMask, relaxed);
  if (!retry.temarmor.empty()) {
    imgMask = relaxedMask;
    return retry;
  }

  return result;
}

// 绘画灯条，test用途
void drawLights(cv::Mat &result, const std::vector<light> &Lights) {
  for (int i = 0; i < Lights.size(); i++) {
    cv::Point pTop(Lights[i].top.x, Lights[i].top.y);
    cv::Point pBottom(Lights[i].bottom.x, Lights[i].bottom.y);
    cv::line(result, pTop, pBottom, cv::Scalar(0, 255, 0), 1);

    cv::Point pCenter(cvRound(Lights[i].center.x), cvRound(Lights[i].center.y));
    cv::circle(result, pCenter, 3, cv::Scalar(0, 0, 255), -1);
  }
}

// 画装甲板
void drawArmors(cv::Mat &result, const std::vector<possibleArmor> &trueArmor) {
  for (int i = 0; i < trueArmor.size(); i++) {
    std::vector<cv::Point2f> conners = ordercorners(trueArmor[i]);
    cv::line(result, conners[0], conners[1], cv::Scalar(0, 255, 0), 2);
    cv::line(result, conners[1], conners[2], cv::Scalar(0, 255, 0), 2);
    cv::line(result, conners[2], conners[3], cv::Scalar(0, 255, 0), 2);
    cv::line(result, conners[3], conners[0], cv::Scalar(0, 255, 0), 2);

    int x = (conners[0].x + conners[1].x + conners[2].x + conners[3].x) / 4;
    int y = (conners[0].y + conners[1].y + conners[2].y + conners[3].y) / 4;
    cv::circle(result, cv::Point(x, y), 5, cv::Scalar(0, 0, 255), -1);
  }
}

// 透视拉正warp
cv::Mat warpArmor(const cv::Mat &img, const std::vector<cv::Point2f> &corners) {
  if (corners.size() != 4)
    return cv::Mat(); // 返回空壳,防止非常情况
  double w1 = cv::norm(
      cv::Point2f(corners[3].x - corners[0].x, corners[3].y - corners[0].y));
  double w2 = cv::norm(
      cv::Point2f(corners[2].x - corners[1].x, corners[2].y - corners[1].y));
  double h1 = cv::norm(
      cv::Point2f(corners[1].x - corners[0].x, corners[1].y - corners[0].y));
  double h2 = cv::norm(
      cv::Point2f(corners[2].x - corners[3].x, corners[2].y - corners[3].y));
  // 勾股定理计算向量长度
  float W = std::max(w1, w2);
  float H = std::max(h1, h2);
  if (W < 1 || H < 1)
    return cv::Mat(); // 返回空壳,防止非常情况

  std::vector<cv::Point2f> src(4);
  for (int i = 0; i < 4; i++) {
    src[i] = cv::Point2f(corners[i].x, corners[i].y);
  }
  std::vector<cv::Point2f> dst(4);
  dst[0] = cv::Point2f(0, 0);
  dst[1] = cv::Point2f(0, H);
  dst[2] = cv::Point2f(W, H);
  dst[3] = cv::Point2f(W, 0);

  cv::Mat T = cv::getPerspectiveTransform(src, dst);
  // 4对对应点，OpenCV解出一个3×3透视变换矩阵,用于作为变换的映射指导
  cv::Mat imgWarp;
  cv::warpPerspective(img, imgWarp, T, cv::Size(W, H));
  return imgWarp;
}

// 处理一帧,是的结果可视化
cv::Mat OneFrameProc(const cv::Mat &img, const std::string &name, int colormode,
                     bool saveDebug, bool warpextend) {
  cv::Mat imgMask;
  DetectResult tem = runDetect(img, colormode, imgMask);
  if (saveDebug) {
    cv::imwrite("test/" + name + "_01_mask.png", imgMask);
    cv::Mat imglights = img.clone();
    drawLights(imglights, tem.temlights);
    cv::imwrite("test/" + name + "_02_lights.png", imglights);
  }

  cv::Mat result = img.clone();
  drawArmors(result, tem.temarmor);

  if (warpextend) {
    for (int i = 0; i < tem.temarmor.size(); i++) {
      std::vector<cv::Point2f> conners = ordercorners(tem.temarmor[i]);
      cv::Mat imgWarp = warpArmor(img, conners);
      if (!imgWarp.empty()) {
        cv::imwrite("test/" + name + "_04_warp_" + std::to_string(i) + ".png",
                    imgWarp);
      }
    }
  }

  std::string colorText = "all";
  if (colormode == 0)
    colorText = "red";
  else if (colormode == 1)
    colorText = "blue";

  cv::putText(result, name + " | target=" + colorText, cv::Point(10, 30),
              cv::FONT_HERSHEY_SIMPLEX, 0.7, cv::Scalar(0, 255, 255), 2);

  if (saveDebug) {
    cv::imwrite("test/" + name + "_03_result.png", result);
  }
  return result;
}

//==================================================================================================

//==================================================================================================
// 主函数
int main(int argc, char **argv) // 终端修改参数
{

  // 识别终端参数
  std::string inputPath;
  std::string inputcolormode;
  bool isvideo = false;
  int colormode = 2; // 0红 1蓝 2全

  for (int i = 1; i < argc; i++) {
    std::string arg = argv[i];

    if (arg == "--video") {
      isvideo = true;
      if (i + 1 < argc) {
        inputPath = argv[i + 1];
        i++;
      }
    }

    if (isvideo == false) {
      if (arg == "--img") {
        if (i + 1 < argc) {
          inputPath = argv[i + 1];
          i++;
          //!!注意因为i+1已经被处理了！！！
          cv::Mat imgCheck = cv::imread(inputPath);
          if (imgCheck.empty()) {
            inputPath = "";
          }
        } else {
          inputPath = "";
        }
      }
    }

    if (arg == "--color") {
      if (i + 1 < argc) {
        inputcolormode = argv[i + 1];
        i++;
        if (inputcolormode == "red") {
          colormode = 0;
        } else if (inputcolormode == "blue") {
          colormode = 1;
        } else {
          colormode = 2;
        }
      } else {
        inputcolormode = "all";
      }
    }
  }

  //--------------------------------------------------------------------------------------------------
  // 视频处理
  if (isvideo == true) {
    GloVar.saveDebug = false;
    GloVar.warpextend = false;
    cv::VideoCapture cap(inputPath);
    if (!cap.isOpened()) {
      std::cout << inputPath << "视频打开失败！" << std::endl;
      return -1;
    }
    cv::Mat img;
    double fps = cap.get(cv::CAP_PROP_FPS);
    int delay = 1000 / fps;

    int videoindex = 0;
    while (true) {
      cap.read(img);
      if (img.empty())
        break;

      std::string name = "video_" + std::to_string(videoindex);
      cv::Mat result = OneFrameProc(img, name, colormode, GloVar.saveDebug,
                                    GloVar.warpextend);

      cv::imshow("armor_detector", result);
      int key = cv::waitKey(delay);
      if (key == 'q')
        break;
      videoindex++;
    }
    cap.release();
    cv::destroyAllWindows();
    return 0;
  }

  // 图片处理
  else {
    std::vector<cv::String> imagePaths;
    if (!inputPath.empty())
      imagePaths.push_back(cv::String(inputPath));
    else {
      cv::glob("imgs/*.png", imagePaths, false);
      // 按通配符批量找文件，不进子文件夹
      if (imagePaths.empty()) {
        std::cout << "glob找不到文件" << std::endl;
        return -1;
      }
    }
    for (int i = 0; i < imagePaths.size(); i++) {
      std::string path = imagePaths[i];
      cv::Mat img = cv::imread(path);
      if (img.empty()) {
        std::cout << "读取失败" << path << std::endl;
        continue;
      }
      std::string name = "img_test_" + std::to_string(i);
      cv::Mat result = OneFrameProc(img, name, colormode, GloVar.saveDebug,
                                    GloVar.warpextend);

      cv::imshow("armor_detector", result);
      cv::waitKey(0);
    }

    cv::destroyAllWindows();
    return 0;
  }
}

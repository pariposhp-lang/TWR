/*****************************************************************************
**+------------------------------------------------------------------------+**
**|                                                                        |**
**|                Copyright 2025 Mistral Solutions Pvt Ltd.               |**
**|                          ALL RIGHTS RESERVED.                          |**
**|                                                                        |**
**| This software is protected by copyright law, international agreement   |**
**| and other intellectual property rights. This software may be used only |**
**| in accordance with the terms of such license and with the inclusion of |**
**| the above copyright notice.                                            |**
**|                                                                        |**
**| This software or any other copies thereof are not be provided or       |**
**| otherwise made available to any other person. No title to and/or       |**
**| ownership of the software is hereby transferred.                       |**
**|                                                                        |**
**+------------------------------------------------------------------------+**
*****************************************************************************/

/**
 * \file    dataLog.cpp
 *
 * \brief   API calls to save the Data.
 *
 * This file contains the function definitions to save the data to view or analyse.
 *
 * \author  Lokesh Bankuru
 *
 * \version 01a, 30 June,2025,lb  Created
 */

/*
 *====================
 * Includes
 *====================
 */ 
#include <ctime>
#include <sstream>
#include <iomanip>
#include <iostream>
#include <vector>
#include <fstream>
#include <filesystem>
#include <stdexcept>
#include <opencv2/core.hpp>       // For cv::Mat and basic operations
#include <opencv2/imgproc.hpp>    // For cv::normalize and cv::convertTo
#include <opencv2/imgcodecs.hpp>  // For cv::imwrite
#include "dataLog.h"


std::string getCurrentTimestamp() 
{
    std::time_t now = std::time(nullptr);
    std::tm* localTime = std::localtime(&now);

    std::ostringstream oss;
    oss << std::put_time(localTime, "_%Y-%m-%d_%H-%M-%S");  // Format: YYYYMMDD_HHMMSS
    return oss.str();
}

void saveImage
( 
    const char * filename, 
    float * imageData, 
    uint16_t rowSize, 
    uint16_t colSize,
    int addTimeStamp
)
{
    int colormap = cv::COLORMAP_JET;

    std::filesystem::path folderName = "images";
    std::filesystem::create_directories(folderName);

    // Create binary file path with timestamp
    std::string timestamp = "";
    if(addTimeStamp)
    {
        timestamp = getCurrentTimestamp();
    }
    std::string fullName = std::string(filename) + timestamp + ".png";
    std::filesystem::path fullPath = folderName / fullName;

    cv::Mat image(rowSize, colSize, CV_32FC1, imageData);
    cv::Mat displayable;
    cv::normalize(image, displayable, 0, 255, cv::NORM_MINMAX);
    displayable.convertTo(displayable, CV_8U);

    // Apply colormap
    cv::Mat colorImage;
    cv::applyColorMap(displayable, colorImage, colormap);

    cv::imwrite(fullPath, colorImage);
}

void saveDataToBin
(
    const char * filename, 
    const float * dataPtr, 
    size_t dataSize,
    int addTimeStamp
)
{
    std::filesystem::path folderName = "bin_output";
    std::filesystem::create_directories(folderName);

    // Create binary file path with timestamp    
    std::string timestamp = "";
    if(addTimeStamp)
    {
        timestamp = getCurrentTimestamp();
    }
    std::string fullName = std::string(filename) + timestamp + ".bin";

    std::filesystem::path fullPath = folderName / fullName;

    std::ofstream outFile(fullPath, std::ios::out | std::ios::binary);
    if (outFile.is_open()) {
        outFile.write(reinterpret_cast<const char*>(dataPtr), dataSize);
        outFile.close();
    } else {
        std::cerr << "Failed to open file for writing!" << std::endl;
    }
}

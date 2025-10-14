import React, { useEffect, useState } from 'react';
import './App.css';
import FileUpload from './components/FileUpload';
import MeshViewer from './components/MeshViewer';
import { API_BASE_URL } from './config';

function App() {
  const [selectedFile, setSelectedFile] = useState<File | null>(null);
  const [jobId, setJobId] = useState<string | null>(null);
  const [jobStatus, setJobStatus] = useState<string | null>(null);
  const [uploadStatus, setUploadStatus] = useState<'idle' | 'uploading' | 'success' | 'error'>('idle');
  const [uploadMessage, setUploadMessage] = useState<string>('');
  const [downloadUrl, setDownloadUrl] = useState<string | null>(null);

  const handleFileSelect = (file: File) => {
    setSelectedFile(file);
    setUploadStatus('idle');
    setUploadMessage('');
    setJobId(null);
    setJobStatus(null);
    setDownloadUrl(null);
  };

  const handleUpload = async (file: File) => {
    console.log('=== UPLOAD STARTED ===');
    console.log('File:', file.name, file.size, file.type);
    setUploadStatus('uploading');
    setUploadMessage('Getting upload URL...');
    setJobId(null);
    setJobStatus(null);

    try {
      // 1) Ask backend for presigned URL
      setUploadMessage('Getting upload URL...');
      const presignRes = await fetch(`${API_BASE_URL}/api/uploads/presigned-url`, {
        method: 'POST',
        headers: { 'Content-Type': 'application/json' }
      });
      if (!presignRes.ok) {
        throw new Error(`Failed to get upload URL: ${presignRes.status}`);
      }
      const presignData = await presignRes.json();
      
      console.log('Presigned response:', presignData);

      const { url, fields, object_id } = presignData;

      // 2) Upload the file to S3 using presigned POST
      setUploadMessage('Uploading file to S3...');
      const formData = new FormData();

      // Add all the fields from the presigned POST in the EXACT order S3 expects
      // The order is critical for S3 presigned POST validation
      const orderedFields = ['key', 'AWSAccessKeyId', 'x-amz-security-token', 'policy', 'signature'];

      orderedFields.forEach(fieldName => {
        if (fields[fieldName]) {
          formData.append(fieldName, fields[fieldName]);
        }
      });

      // Add any other fields that might be present but not in our ordered list
      Object.keys(fields).forEach(key => {
        if (!orderedFields.includes(key)) {
          formData.append(key, fields[key]);
        }
      });

      // Add the file LAST - this is absolutely critical for S3 presigned POST
      formData.append('file', file);

      console.log("Uploading to S3...");
      console.log("S3 URL:", url);
      console.log("S3 Fields:", fields);
      console.log("Current client time:", new Date().toISOString());
      console.log("FormData entries:");
      const entries = Array.from(formData.entries());
      
      entries.forEach(([key, value]) => {
        console.log(`  ${key}:`, value);
      });
      
      const uploadRes = await fetch(url, {
        method: 'POST',
        body: formData
        // Note: Don't set Content-Type header - let the browser set it with boundary
      });
      
      if (!uploadRes.ok) {
        const errorText = await uploadRes.text();
        console.error('Upload error response:', errorText);
        console.error('Upload error status:', uploadRes.status);
        console.error('Upload error statusText:', uploadRes.statusText);
        console.error('Upload error headers:', Object.fromEntries(uploadRes.headers.entries()));
        
        // Check for specific S3 error conditions
        if (uploadRes.status === 403) {
          throw new Error(`Upload failed: Access denied (${uploadRes.status}). This could be due to expired credentials, clock skew, or incorrect field ordering. Error: ${errorText}`);
        } else if (uploadRes.status === 400 && errorText.includes('expired')) {
          throw new Error(`Upload failed: Token expired (${uploadRes.status}). This could be due to clock skew between client and server. Error: ${errorText}`);
        } else if (uploadRes.status === 400 && errorText.includes('signature')) {
          throw new Error(`Upload failed: Signature mismatch (${uploadRes.status}). This could be due to incorrect field ordering or clock skew. Error: ${errorText}`);
        } else {
          throw new Error(`Upload failed: ${uploadRes.status} - ${errorText}`);
        }
      }

      // 3) Submit a job to the backend
      setUploadMessage('Submitting job...');
      const jobRes = await fetch(`${API_BASE_URL}/api/jobs`, {
        method: 'POST',
        headers: { 'Content-Type': 'application/json' },
        body: JSON.stringify({ object_id: object_id })
      });
      if (!jobRes.ok) {
        throw new Error(`Job submission failed: ${jobRes.status}`);
      }
      
      // Set the job ID for status tracking
      setJobId(object_id);
      setUploadStatus('success');
      setUploadMessage('File uploaded and job submitted successfully!');
      console.log('=== UPLOAD SUCCESS ===');
    } catch (err: any) {
      console.error('=== UPLOAD ERROR ===', err);
      setUploadStatus('error');
      setUploadMessage(`Upload failed: ${err?.message || 'Unexpected error during upload'}`);
    }
  };

  // Poll job status if we have a job id
  useEffect(() => {
    if (!jobId) return;
    let isCancelled = false;
    const interval = setInterval(async () => {
      try {
        const res = await fetch(`${API_BASE_URL}/api/jobs/${jobId}/status`);
        if (!res.ok) return;
        const data = await res.json();
        if (!isCancelled) {
          setJobStatus(data.status || 'unknown');

          // If job is completed, fetch the download URL
          if (data.status === 'completed' && !downloadUrl) {
            fetchDownloadUrl(jobId);
          }
        }
      } catch (_) {}
    }, 3000);
    return () => {
      isCancelled = true;
      clearInterval(interval);
    };
  }, [jobId, downloadUrl]);

  const fetchDownloadUrl = async (jobId: string) => {
    try {
      const res = await fetch(`${API_BASE_URL}/api/jobs/${jobId}/download`);
      if (!res.ok) {
        console.error('Failed to fetch download URL');
        return;
      }
      const data = await res.json();
      setDownloadUrl(data.url);
    } catch (err) {
      console.error('Error fetching download URL:', err);
    }
  };

  const handleDownload = () => {
    if (downloadUrl) {
      window.open(downloadUrl, '_blank');
    }
  };

  return (
    <div className="App">
      <header className="App-header">
        <h1>Meshing as a Service</h1>
        <p>Upload your .obj file to generate a volume mesh</p>
      </header>
      
      <main className="App-main">
        <div className="upload-section">
          <h2>Step 1: Upload Your Surface Mesh</h2>
          <FileUpload onFileSelect={handleFileSelect} />
        </div>
        
        {selectedFile && (
          <div className="viewer-section">
            <h2>Step 2: Preview Your Model</h2>
            <MeshViewer file={selectedFile} onUpload={handleUpload} />
            
            {/* Upload Status */}
            {uploadStatus !== 'idle' && (
              <div className="upload-status" style={{ 
                marginTop: '15px', 
                padding: '10px', 
                borderRadius: '4px',
                backgroundColor: uploadStatus === 'success' ? '#d4edda' : 
                               uploadStatus === 'error' ? '#f8d7da' : '#d1ecf1',
                border: uploadStatus === 'success' ? '1px solid #c3e6cb' : 
                       uploadStatus === 'error' ? '1px solid #f5c6cb' : '1px solid #bee5eb',
                color: uploadStatus === 'success' ? '#155724' : 
                      uploadStatus === 'error' ? '#721c24' : '#0c5460'
              }}>
                <div style={{ display: 'flex', alignItems: 'center', gap: '8px' }}>
                  {uploadStatus === 'uploading' && (
                    <div style={{ 
                      width: '16px', 
                      height: '16px', 
                      border: '2px solid #0c5460',
                      borderTop: '2px solid transparent',
                      borderRadius: '50%',
                      animation: 'spin 1s linear infinite'
                    }} />
                  )}
                  {uploadStatus === 'success' && <span>✅</span>}
                  {uploadStatus === 'error' && <span>❌</span>}
                  <span>{uploadMessage}</span>
                </div>
              </div>
            )}
          </div>
        )}

        {jobId && (
          <div className="job-section">
            <h2>Step 3: Job Status</h2>
            <div style={{ 
              padding: '15px', 
              backgroundColor: '#f8f9fa', 
              borderRadius: '4px',
              border: '1px solid #dee2e6'
            }}>
              <p><strong>Job ID:</strong> <code style={{ 
                backgroundColor: '#e9ecef', 
                padding: '2px 6px', 
                borderRadius: '3px',
                fontSize: '14px'
              }}>{jobId}</code></p>
              <p><strong>Status:</strong> <span style={{
                padding: '4px 8px',
                borderRadius: '12px',
                fontSize: '14px',
                fontWeight: 'bold',
                backgroundColor: jobStatus === 'completed' ? '#d4edda' : 
                               jobStatus === 'failed' ? '#f8d7da' : '#fff3cd',
                color: jobStatus === 'completed' ? '#155724' : 
                      jobStatus === 'failed' ? '#721c24' : '#856404'
              }}>{jobStatus ?? 'starting…'}</span></p>
              {jobStatus === 'completed' && (
                <div style={{ marginTop: '10px' }}>
                  <p style={{ color: '#28a745', marginBottom: '10px' }}>
                    🎉 Your mesh processing is complete!
                  </p>
                  {downloadUrl ? (
                    <>
                      <button
                        onClick={handleDownload}
                        style={{
                          padding: '10px 20px',
                          backgroundColor: '#28a745',
                          color: 'white',
                          border: 'none',
                          borderRadius: '4px',
                          fontSize: '16px',
                          fontWeight: 'bold',
                          cursor: 'pointer',
                          transition: 'background-color 0.2s'
                        }}
                        onMouseOver={(e) => e.currentTarget.style.backgroundColor = '#218838'}
                        onMouseOut={(e) => e.currentTarget.style.backgroundColor = '#28a745'}
                      >
                        📥 Download VTU File
                      </button>
                      <p style={{ marginTop: '15px', color: '#666', fontSize: '14px' }}>
                        View model online via{' '}
                        <a
                          href="https://kitware.github.io/glance/app/"
                          target="_blank"
                          rel="noopener noreferrer"
                          style={{ color: '#007bff', textDecoration: 'none' }}
                        >
                          Kitware Glance
                        </a>
                      </p>
                    </>
                  ) : (
                    <p style={{ color: '#666', fontStyle: 'italic' }}>
                      Preparing download link...
                    </p>
                  )}
                </div>
              )}
            </div>
          </div>
        )}
      </main>
    </div>
  );
}

export default App;
